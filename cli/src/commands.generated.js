// Generated from api/signalbox.openrpc.json by tools/apigen (gen-cli.mjs). Do not edit: change the schema and run npm run generate.
// SPDX-License-Identifier: MIT

export const API_VERSION = "0.1.0";

/** One command per API method. */
export const commands = [
  {
    "namespace": "session",
    "verb": "hello",
    "method": "session.hello",
    "summary": "Identify the server and list what it can do.",
    "description": "Call this first. It reports the app and API versions, the engine's sample rate, and optional capabilities such as 'faust' (live-coded Faust modules).",
    "params": [
      {
        "name": "client",
        "flag": "client",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "A short name for your program, shown in Signalbox's log."
      }
    ],
    "example": {
      "name": "Say hello",
      "argv": [
        "session",
        "hello",
        "--client",
        "my-script"
      ]
    }
  },
  {
    "namespace": "transport",
    "verb": "play",
    "method": "transport.play",
    "summary": "Start playback.",
    "description": "Starts every clock from its current position. Calling it while already playing does nothing.",
    "params": [],
    "example": {
      "name": "Play",
      "argv": [
        "transport",
        "play"
      ]
    }
  },
  {
    "namespace": "transport",
    "verb": "stop",
    "method": "transport.stop",
    "summary": "Stop playback and return to the start.",
    "description": "Stops the transport (and recording), silences held notes and moves every clock back to quarter 0.",
    "params": [],
    "example": {
      "name": "Stop",
      "argv": [
        "transport",
        "stop"
      ]
    }
  },
  {
    "namespace": "transport",
    "verb": "get",
    "method": "transport.get",
    "summary": "Read the transport state.",
    "params": [],
    "example": {
      "name": "Read the transport",
      "argv": [
        "transport",
        "get"
      ]
    }
  },
  {
    "namespace": "transport",
    "verb": "record",
    "method": "transport.record",
    "summary": "Start or stop recording.",
    "description": "Recording starts playback if it is stopped. Each armed track gets a new clip when recording stops; recording.finished reports it.",
    "params": [
      {
        "name": "on",
        "flag": "on",
        "required": true,
        "positional": true,
        "type": "boolean",
        "description": "True to record into every armed track, false to stop recording and keep playing."
      }
    ],
    "example": {
      "name": "Record",
      "argv": [
        "transport",
        "record",
        "true"
      ]
    }
  },
  {
    "namespace": "transport",
    "verb": "locate",
    "method": "transport.locate",
    "summary": "Move the playhead.",
    "description": "Every clock jumps to where it would be at that moment. Works while playing or stopped. While playing with launch quantize on, it waits for the next grid line (see transport.setQuantize).",
    "params": [
      {
        "name": "seconds",
        "flag": "seconds",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where to go, in seconds from the start of the timeline."
      }
    ],
    "example": {
      "name": "Go to 2 seconds",
      "argv": [
        "transport",
        "locate",
        "2"
      ]
    }
  },
  {
    "namespace": "transport",
    "verb": "set-loop",
    "method": "transport.setLoop",
    "summary": "Turn the loop on or off and set its range.",
    "params": [
      {
        "name": "enabled",
        "flag": "enabled",
        "required": true,
        "positional": true,
        "type": "boolean",
        "description": "True to loop."
      },
      {
        "name": "startSeconds",
        "flag": "start-seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Loop start in seconds. Defaults to the current loop start."
      },
      {
        "name": "endSeconds",
        "flag": "end-seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Loop end in seconds; must be after the start. Defaults to the current loop end."
      }
    ],
    "example": {
      "name": "Loop the first 4 seconds",
      "argv": [
        "transport",
        "set-loop",
        "true",
        "--start-seconds",
        "0",
        "--end-seconds",
        "4"
      ]
    }
  },
  {
    "namespace": "transport",
    "verb": "set-punch",
    "method": "transport.setPunch",
    "summary": "Turn punch in/out on or off and set its range.",
    "description": "With punch on, transport.record only records between inSeconds and outSeconds. Pressed before the punch-in point, Record plays and drops into record there on the exact sample (TransportState.recordWaiting is true until then); at the punch-out point recording ends and playback carries on. Pressed past the punch-out point, Record records as if punch were off. Saved with the project. Undoable.",
    "params": [
      {
        "name": "enabled",
        "flag": "enabled",
        "required": true,
        "positional": true,
        "type": "boolean",
        "description": "True to punch."
      },
      {
        "name": "inSeconds",
        "flag": "in-seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Where recording starts, in seconds. Defaults to the current punch-in point."
      },
      {
        "name": "outSeconds",
        "flag": "out-seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Where recording ends, in seconds; must be after inSeconds. Defaults to the current punch-out point."
      }
    ],
    "example": {
      "name": "Record only bars 3 and 4 (at 120 BPM)",
      "argv": [
        "transport",
        "set-punch",
        "true",
        "--in-seconds",
        "4",
        "--out-seconds",
        "8"
      ]
    }
  },
  {
    "namespace": "transport",
    "verb": "set-count-in",
    "method": "transport.setCountIn",
    "summary": "Set how many bars are counted in before recording.",
    "description": "When Record is pressed while stopped, the engine first clicks this many bars of the first clock, at the tempo and meter under the playhead, while the playhead stands still; recording then starts on the sample the last bar ends. TransportState.recordWaiting is true and countInLeftSeconds counts down meanwhile. Play, Stop or record off during the count cancels it. No count-in happens when Record is pressed while already playing. Saved with the project.",
    "params": [
      {
        "name": "bars",
        "flag": "bars",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "Bars to count, 0 to 8; 0 turns the count-in off."
      }
    ],
    "example": {
      "name": "Count one bar in",
      "argv": [
        "transport",
        "set-count-in",
        "1"
      ]
    }
  },
  {
    "namespace": "transport",
    "verb": "set-metronome",
    "method": "transport.setMetronome",
    "summary": "Turn the metronome on or off, and say where it clicks.",
    "description": "A click on every beat of a clock while playing, higher on the bar line. It is never part of an export, a bounce or a freeze. By default it goes to outputs 1-2 at full level and follows the first clock. `output` sends it (and the count-in) to another pair, such as 3 for outputs 3-4 feeding in-ears, so the audience does not hear it; a pair the audio device does not have stays silent. `levelDb` sets how loud, `clock` which clock it follows. What is left out stays as it was. Saved with the project.",
    "params": [
      {
        "name": "on",
        "flag": "on",
        "required": true,
        "positional": true,
        "type": "boolean",
        "description": "True to click."
      },
      {
        "name": "output",
        "flag": "output",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "The left output of the pair to click on: 1, 3, 5 and so on."
      },
      {
        "name": "levelDb",
        "flag": "level-db",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The click's level in dB, -60 to 12. 0 is the usual level."
      },
      {
        "name": "clock",
        "flag": "clock",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The clock the metronome follows."
      }
    ],
    "example": {
      "name": "Metronome on",
      "argv": [
        "transport",
        "set-metronome",
        "true"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "list",
    "method": "clocks.list",
    "summary": "List every clock with its tempo, meter, link and position.",
    "params": [],
    "example": {
      "name": "List clocks",
      "argv": [
        "clocks",
        "list"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "get",
    "method": "clocks.get",
    "summary": "Read one clock.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      }
    ],
    "example": {
      "name": "Read clock a",
      "argv": [
        "clocks",
        "get",
        "a"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "add",
    "method": "clocks.add",
    "summary": "Add a clock.",
    "description": "The new clock starts at the current position of the timeline. Up to 64 clocks.",
    "params": [
      {
        "name": "bpm",
        "flag": "bpm",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Starting tempo. Default 120."
      },
      {
        "name": "numerator",
        "flag": "numerator",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "Beats per bar. Default 4."
      },
      {
        "name": "denominator",
        "flag": "denominator",
        "required": false,
        "positional": false,
        "type": "integer",
        "enum": [
          1,
          2,
          4,
          8,
          16,
          32
        ],
        "description": "Beat unit. Default 4."
      },
      {
        "name": "id",
        "flag": "id",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The id you want. If it is taken or left out, Signalbox picks one."
      }
    ],
    "example": {
      "name": "Add a 5/4 clock at 100 BPM",
      "argv": [
        "clocks",
        "add",
        "--bpm",
        "100",
        "--numerator",
        "5",
        "--denominator",
        "4",
        "--id",
        "c"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "set-tempo",
    "method": "clocks.setTempo",
    "summary": "Change a clock's tempo.",
    "description": "The change applies within one audio block and keeps the clock's position continuous. Setting the tempo of a linked clock unlinks it first. Clocks linked to this one follow the new tempo.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "bpm",
        "flag": "bpm",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Quarter notes per minute."
      }
    ],
    "example": {
      "name": "Set clock a to 132 BPM",
      "argv": [
        "clocks",
        "set-tempo",
        "a",
        "132"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "set-meter",
    "method": "clocks.setMeter",
    "summary": "Change a clock's meter.",
    "description": "Applies within one audio block. Metronome tracks on the clock follow the new meter.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "numerator",
        "flag": "numerator",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "Beats per bar."
      },
      {
        "name": "denominator",
        "flag": "denominator",
        "required": true,
        "positional": true,
        "type": "integer",
        "enum": [
          1,
          2,
          4,
          8,
          16,
          32
        ],
        "description": "The note value of one beat: 4 for quarters, 8 for eighths."
      }
    ],
    "example": {
      "name": "Put clock b in 5/8",
      "argv": [
        "clocks",
        "set-meter",
        "b",
        "5",
        "8"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "set-key",
    "method": "clocks.setKey",
    "summary": "Set or clear the key of a clock.",
    "description": "A clock's key is the root note and scale of everything that follows it. Scale MIDI effects whose Key is set to Clock move notes into it, and the piano roll shades the notes outside it. It changes no notes by itself, except in pattern clips written in steps of the key (`s1 s3 s5`), which are read again in the new key. Leave out scale to clear the key. It is one undo step and is saved with the project.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "root",
        "flag": "root",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "The root note: 0 is C, 1 is C sharp, up to 11 for B. Ignored when the key is cleared."
      },
      {
        "name": "scale",
        "flag": "scale",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "major",
          "minor",
          "dorian",
          "phrygian",
          "lydian",
          "mixolydian",
          "harmonicMinor",
          "majorPentatonic",
          "minorPentatonic",
          "blues",
          "wholeTone",
          "chromatic",
          "melodicMinor",
          "locrian"
        ],
        "description": "The scale. Without it the clock has no key."
      }
    ],
    "example": {
      "name": "Put clock a in D minor",
      "argv": [
        "clocks",
        "set-key",
        "a",
        "--root",
        "2",
        "--scale",
        "minor"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "key-chords",
    "method": "clocks.keyChords",
    "summary": "List the chords a clock's key offers: one on each step of its scale.",
    "description": "The chords built in thirds on each step of the key in force on the clock (C major gives C, Dm, Em, F, G, Am, Bdim; with `sevenths`, Cmaj7, Dm7, Em7, Fmaj7, G7, Am7, Bm7b5). Use them to write a progression that fits: `clocks.setChords` or `clocks.writeChords` takes them from here. Only scales of seven notes have them; a step whose stack of thirds is no chord in the list is left out. Changes nothing. Refused when the clock has no key at that place.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "at",
        "flag": "at",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The quarter of the clock whose key is meant, for a clock with key changes. Default 0."
      },
      {
        "name": "sevenths",
        "flag": "sevenths",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Four-note chords in place of triads. Default false."
      }
    ],
    "example": {
      "name": "The chords of D minor",
      "argv": [
        "clocks",
        "key-chords",
        "a"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "progressions",
    "method": "clocks.progressions",
    "summary": "List stock chord progressions spelled in a clock's key.",
    "description": "The progressions the chord menu's Write a progression from here offers, in the key of the clock: each as the steps of the scale its chords stand on and as chord text, a bar a chord, ready for `clocks.writeChords` (`C | G | Am | F`). Some have a name (Canon, Twelve-bar blues); the others are known by their chords. A scale without seven notes offers no chords and so no progressions. To make each chord last two bars or half a bar afterwards, use `clocks.paceChords`. Changes nothing.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "at",
        "flag": "at",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The quarter of the clock whose key is meant, for a clock with key changes. Default 0."
      }
    ],
    "example": {
      "name": "In A minor",
      "argv": [
        "clocks",
        "progressions",
        "a"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "chord-numerals",
    "method": "clocks.chordNumerals",
    "summary": "Read a clock's chords as Roman numerals in its key.",
    "description": "What each chord on the chord lane is in the key at its place: G7 in C major is `V7`, A minor `vi`, Bb `bVII`. Numerals say how a progression works whatever key it is in, which is what an agent needs to compare it with another, continue it or explain it. The numeral counts the steps of the key's own scale when it has seven notes (in A minor, C is `III`) and of the major scale otherwise; small letters mean a minor third; `°` is diminished and `ø` half diminished. `inKey` says whether every tone of the chord is a note of the scale. A chord where the clock has no key has `numeral`, `inKey` and `key` null. `text` is the numerals in order, one space apart. Read-only.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      }
    ],
    "example": {
      "name": "Four chords in C major",
      "argv": [
        "clocks",
        "chord-numerals",
        "a"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "chord-chart",
    "method": "clocks.chordChart",
    "summary": "Read the song's chords as a chart: sections, bars and bar lines.",
    "description": "The chord lane written out the way a player reads it. The first line has the key at the start, the tempo and the meter. Then comes each section of the song (the stretch from one marker to the next, as `markers.outline` finds them; what lies before the first marker is called Start) with its name and length, and its bars four to a line between bar lines: `| Dm9 | G13 | Cmaj9 | A7b13 |`. Chords that share a bar stand side by side, and a bar that repeats the single chord of the bar before is written `%`. With `numerals` the chords are written by their place in the key at each chord (`ii9`, `V13`), which reads the same in any key and goes back in through `clocks.writeChords`; a chord where the clock has no key keeps its name. A song without markers or clips is charted as one stretch to the end of its last chord's bar. Refused with 1004 when the clock has no chords. Read-only.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "numerals",
        "flag": "numerals",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Write each chord by its place in the key instead of by name. Default false."
      }
    ],
    "example": {
      "name": "Eight bars in C major",
      "argv": [
        "clocks",
        "chord-chart",
        "a"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "write-chart",
    "method": "clocks.writeChart",
    "summary": "Write a whole chord chart: rows of chords and the names of the sections.",
    "description": "A song's harmony and form in one text, the way charts are passed around. Each line is a row of chords as `clocks.writeChords` reads them (`| C | % | F G | G7 |`, or without bar lines a bar for each chord; numerals and numbers where the clock has a key at `at`), or the name of the section that starts with the next row. A line is a name when it is not chords, and always when it ends in `:`, stands in `[brackets]` or carries a note in parentheses such as `(8 bars)`, which is how to name a section `A` or `B`. Blank lines are skipped, and so is a first line that tells the tempo, so what `clocks.chordChart` returns can be written back as it is. The chords are written from `at` on as by `clocks.writeChords`, and each named section gets a marker where its first row starts, the same name in the same colour; when the chart names any section, markers that were inside the stretch it covers are replaced. One undo step. Fails with 1004 and changes nothing when the chart has no chords or a word in a row of chords is not a chord.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "text",
        "flag": "text",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The chart, a row or a section name per line."
      },
      {
        "name": "at",
        "flag": "at",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The quarter of the clock where the first bar starts. Default 0."
      }
    ],
    "example": {
      "name": "A verse and a chorus",
      "argv": [
        "clocks",
        "write-chart",
        "a",
        "Verse\n| C | % | F G | G7 |\n\nChorus\n| Am | F | C | G |"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "set-tuning",
    "method": "clocks.setTuning",
    "summary": "Set or clear the tuning of a clock.",
    "description": "A clock's tuning says where each key sounds when it is not the usual twelve equal steps to the octave. Every note the clock's tracks play (from clips, from their MIDI effects and from a keyboard played live) then sounds at the nearest key to its tuned pitch, on a MIDI channel of its own with a pitch bend for the rest, the way notes with expression do (MPE): the built-in synth, MPE instruments and MPE hardware play it as written. Clips and MIDI effects keep working with the notes as written; the tuning is applied last, just before the instrument. Give one of `preset` (an id from clocks.tunings), `cents` (the steps of one period above the root, rising, the last one the period: 1200 for an octave) or `scala` (the text of a Scala .scl file). With none of them the clock goes back to twelve equal steps. `a4` is concert pitch, with or without one of those: what the A above middle C sounds at in Hz (432, say), which moves every key by the same amount; left out, it is 440. A tuning with N steps repeats every N keys, so with 19 equal steps an octave is 19 keys. `keys` is a keyboard map for when the keys should not simply take the notes one after another: one entry for each key of a round starting at the root, each the note of the scale that key plays (0 is the root's own) or -1 for a key that stays silent; a seven-note scale on the white keys is [0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6]. It is one undo step and is saved with the project.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "preset",
        "flag": "preset",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The id of a tuning from clocks.tunings, such as just, meantone, 19equal or bohlen-pierce."
      },
      {
        "name": "cents",
        "flag": "cents",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "The steps of one period above the root, in cents, rising; the last is the period. [100, 200, ... 1200] is twelve equal steps."
      },
      {
        "name": "scala",
        "flag": "scala",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The text of a Scala scale file (.scl)."
      },
      {
        "name": "root",
        "flag": "root",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "The key that keeps its usual pitch; the tuning is laid out from it in both directions. 60 is middle C, 69 is the A at 440 Hz."
      },
      {
        "name": "a4",
        "flag": "a4",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Concert pitch: what the A above middle C sounds at, in Hz. Every key moves with it."
      },
      {
        "name": "kbm",
        "flag": "kbm",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The text of a Scala keyboard mapping (.kbm), to go with the scale: the key it starts on becomes `root`, its reference key and frequency set `a4`, its first and last key become `firstKey` and `lastKey`, and a map that skips or reorders keys becomes `keys` and `keysOctave`."
      },
      {
        "name": "keys",
        "flag": "keys",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "A keyboard map: for each key of a round starting at `root`, the note of the scale it plays (0 is the root's own note), or -1 for a key that stays silent. After the last entry the map starts again `keysOctave` notes higher. Not together with `kbm`."
      },
      {
        "name": "keysOctave",
        "flag": "keys-octave",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How many notes of the scale higher each round of `keys` starts. Left out, one period of the scale (12 without a scale)."
      },
      {
        "name": "firstKey",
        "flag": "first-key",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "The lowest key that plays; the keys below it stay silent."
      },
      {
        "name": "lastKey",
        "flag": "last-key",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "The highest key that plays; the keys above it stay silent."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "A name to show for `cents`. A preset is shown by its own name and a Scala file by its description."
      }
    ],
    "example": {
      "name": "Put clock a in quarter tones around A 440",
      "argv": [
        "clocks",
        "set-tuning",
        "a",
        "--preset",
        "24equal",
        "--root",
        "69"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "tunings",
    "method": "clocks.tunings",
    "summary": "List the tunings that come with Signalbox.",
    "description": "The presets clocks.setTuning takes by id: just intonation, historical temperaments, equal divisions of the octave and Bohlen-Pierce. Each comes with its steps in cents, so a program can show or change them and send the result as `cents`.",
    "params": [],
    "example": {
      "name": "Just intonation comes first",
      "argv": [
        "clocks",
        "tunings"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "set-key-changes",
    "method": "clocks.setKeyChanges",
    "summary": "Set the key changes along a clock.",
    "description": "The key from `clocks.setKey` holds from the clock's start. Each change here takes over from its place on: Scale MIDI effects whose Key is set to Clock follow the key in force at each note. A change with no scale is a stretch with no key. The list replaces the one before and an empty list clears it; two changes at one place keep the later one, and a change that repeats the key before it is dropped. It is one undo step and is saved with the project.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "changes",
        "flag": "changes",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The key changes, in any order."
      }
    ],
    "example": {
      "name": "Go up a tone at bar 9 of clock a",
      "argv": [
        "clocks",
        "set-key-changes",
        "a",
        "[{\"at\":32,\"root\":2,\"scale\":\"major\"}]"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "set-chords",
    "method": "clocks.setChords",
    "summary": "Set the chords along a clock.",
    "description": "A clock can carry a chord progression: each chord holds from its quarter until the next one. Scale MIDI effects whose Key is set to Chord move notes onto the tones of the chord playing at that moment, the arrangement shows the chords above the ruler, and programs read them from `state.get` to write parts that fit. The list replaces the one before; an empty list clears it. A chord of type `none` marks a stretch with no chord. It is one undo step and is saved with the project.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "chords",
        "flag": "chords",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "Every chord along the clock."
      }
    ],
    "example": {
      "name": "Four bars: C, A minor, F major seventh, G seventh",
      "argv": [
        "clocks",
        "set-chords",
        "a",
        "[{\"at\":0,\"root\":0,\"type\":\"maj\"},{\"at\":4,\"root\":9,\"type\":\"min\"},{\"at\":8,\"root\":5,\"type\":\"maj7\"},{\"at\":12,\"root\":7,\"type\":\"7\"}]"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "colour-chords",
    "method": "clocks.colourChords",
    "summary": "Make a clock's chords plainer or richer: triads, sevenths or ninths.",
    "description": "The chords that start from `from` up to `to` (all of them when both are left out) become their plain triads, or gain a seventh or a ninth. When the clock has a key at `from` the sevenths and ninths are the key's own: in C major C becomes Cmaj7, G becomes G7, and E minor stays a seventh when ninths are asked for, its ninth lying outside the key. Without a key a major chord gets a major seventh and a minor chord a minor seventh, and a chord that already has a seventh keeps its kind. Suspended and augmented chords and `none` are left alone; a bass note stays. One undo step.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "colour",
        "flag": "colour",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "triads",
          "sevenths",
          "ninths"
        ],
        "description": "`triads`, `sevenths` (the default) or `ninths`."
      },
      {
        "name": "from",
        "flag": "from",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The quarter the change starts at. Default 0."
      },
      {
        "name": "to",
        "flag": "to",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The quarter it stops before. Default: the end."
      }
    ],
    "example": {
      "name": "C G Am F with the sevenths of C major",
      "argv": [
        "clocks",
        "colour-chords",
        "a"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "step-bass",
    "method": "clocks.stepBass",
    "summary": "Put thirds and fifths in the bass where that makes the bass line move by step.",
    "description": "Among the chords that start in the stretch, one whose root leaps from the bass note before it gets its third or its fifth in the bass when that note lies a step (one or two semitones) from the bass note before and from the bass note after: C G Am becomes C G/B Am. Chords that already connect by step, chords that have a bass note of their own, and those no inversion helps are left alone, as are the first and last chord of the lane. With `roots` every bass note in the stretch is taken away instead, so the roots are back in the bass. The parts written from the chords (`clips.fromChords` with a bass part) and the Scale effect follow the bass notes. One undo step; nothing changes and no step is taken when no chord qualifies.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "roots",
        "flag": "roots",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "True to take the bass notes away instead. Default false."
      },
      {
        "name": "from",
        "flag": "from",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The quarter the change starts at. Default 0."
      },
      {
        "name": "to",
        "flag": "to",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The quarter it stops before. Default: the end."
      }
    ],
    "example": {
      "name": "C G Am F with the bass walking down",
      "argv": [
        "clocks",
        "step-bass",
        "a"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "fit-parts",
    "method": "clocks.fitParts",
    "summary": "Fit every part to the clock's chords, after the chords changed.",
    "description": "Clips do not follow the chord lane by themselves: change a chord and the parts written earlier still play the old one. This moves the notes of every MIDI clip on the clock's tracks that play notes (drum tracks are left alone) onto the chords as they are now, the way `clips.fitToChords` does for one clip: each note goes to the nearest tone of the chord in force where it starts. With `from` and `to` only clips that overlap that stretch are done. Linked clips are done once. Notes that step between chord tones land on chord tones too, so a melody comes out plainer; a clip that loops is fitted to the chords under its first pass. One undo step, and none when every note already fits.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock whose chords and tracks are meant."
      },
      {
        "name": "from",
        "flag": "from",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Only clips that overlap the stretch from here, in quarters of the clock. Default: every clip."
      },
      {
        "name": "to",
        "flag": "to",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The end of that stretch."
      }
    ],
    "example": {
      "name": "The bells follow a new chord",
      "argv": [
        "clocks",
        "fit-parts",
        "b"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "pace-chords",
    "method": "clocks.paceChords",
    "summary": "Spread a clock's chords out or pull them together.",
    "description": "Every chord after `from` moves so that it lies `factor` times as far from `from`: with 2 each chord lasts twice as long, with 0.5 half as long. Chords at or before `from` stay. Use it for a progression that should change every two bars, or twice a bar. One undo step.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "from",
        "flag": "from",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The quarter the chords are spread from. Default 0."
      },
      {
        "name": "factor",
        "flag": "factor",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "How many times as long each chord lasts."
      }
    ],
    "example": {
      "name": "A chord every two bars",
      "argv": [
        "clocks",
        "pace-chords",
        "a",
        "2"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "push-chords",
    "method": "clocks.pushChords",
    "summary": "Bring a clock's chord changes in an eighth early, or put them back on the beat.",
    "description": "Pushed chords, the way a band anticipates a change: every chord that starts on a whole quarter after `from` and before `to` comes in an eighth early (`by: \"sixteenth\"` for a sixteenth). The chord at `from` itself stays, and so does a chord already off the beat, so calling it twice changes nothing more. Parts written from the chords afterwards (`clips.fromChords`, `clips.partsFromChords`) and the tools that follow the chords take the pushed places. `by: \"none\"` goes the other way: chords in the stretch that are off the beat move to the next whole quarter. One undo step; nothing changes and no step is taken when no chord moves.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "from",
        "flag": "from",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Chords after this quarter move. Default: every chord but one at the very start."
      },
      {
        "name": "to",
        "flag": "to",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Chords before this quarter move. Default: to the end."
      },
      {
        "name": "by",
        "flag": "by",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "eighth",
          "sixteenth",
          "none"
        ],
        "description": "How early. Default `eighth`."
      }
    ],
    "example": {
      "name": "Every change an eighth early",
      "argv": [
        "clocks",
        "push-chords",
        "a"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "repeat-chords",
    "method": "clocks.repeatChords",
    "summary": "Write a stretch of a clock's chords again and again after it.",
    "description": "The chords sounding from `from` up to `to` are written again from `to` on, pass after pass, until `until` (all in quarters), over what was there. The chord sounding at `from` opens each pass, and the chord that sounded at `until` is put back there. Use it to fill a song with a progression written once. Refused when no chord sounds in the stretch. One undo step.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "from",
        "flag": "from",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where the stretch to repeat starts, in quarters."
      },
      {
        "name": "to",
        "flag": "to",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where it ends and the copies start."
      },
      {
        "name": "until",
        "flag": "until",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where the copies stop."
      }
    ],
    "example": {
      "name": "Two bars of C and G fill eight",
      "argv": [
        "clocks",
        "repeat-chords",
        "a",
        "0",
        "8",
        "16"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "write-chords",
    "method": "clocks.writeChords",
    "summary": "Write chords along a clock by name.",
    "description": "Chords as people write them: `C Am | Fmaj7 G7`. Bars are separated by `|` and the chords inside a bar share it evenly; without any `|` each chord gets a bar of its own. `%` holds the chord before it and `N.C.` is a stretch with no chord. A chord is a root (a letter, with `#` or `b`) and a type as in ChordType, with the usual other spellings understood (`min`, `-`, `M7`, `+`, `sus`). A slash chord names the note underneath after a `/` (`C/E`, `Dm7/G`). The text starts at `at` and its bars are as long as the clock's meter makes them there. Chords already inside the stretch the text covers are replaced and the rest stay; when chords follow further along, a chord the stretch cuts into picks up again where the text ends (typed past the last chord, the last typed chord holds). Where the clock has a key, a chord may also be written as its place in the key: Roman numerals (`I vi | IV V7`, small letters for minor, `bVII`, `vii°`, `iiø7`) or numbers (`1 6m | 4 5`), read in the key at `at` and stored as the chords they name, so the same line gives the progression in any key. Names and numerals mix freely; a numeral where there is no key fails with 1004. A word that is not a chord fails with 1004 and changes nothing. One undo step.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "text",
        "flag": "text",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The chords, for example `Dm7 G7 | Cmaj7`, or in a key `ii7 V7 | Imaj7`."
      },
      {
        "name": "at",
        "flag": "at",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The quarter of the clock where the first bar starts. Default 0."
      }
    ],
    "example": {
      "name": "Four bars typed from the start",
      "argv": [
        "clocks",
        "write-chords",
        "a",
        "C Am Fmaj7 G7"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "chords-from-clip",
    "method": "clocks.chordsFromClip",
    "summary": "Read the chords a MIDI clip plays and write them along its track's clock.",
    "description": "The reverse of `clips.fromChords`: play or draw the chords, then have them named. A chord is read at each place in the clip where notes start and three or more notes of different names then sound together (starts within an eighth of a quarter count as one place, so a strummed chord is one chord). The lowest note is the root when a chord fits that way, and the bass of a slash chord when it does not; a chord may be played without its fifth, and notes that fit no known chord are passed over. The clip is read as it is heard, loops unrolled. The chords go on the clock the track follows, over the clip's stretch and in place of the chords that were there; chords before and after the clip stay, and a chord that held where the clip ends takes over again there. One undo step. Refused when the clip holds no chords.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      }
    ],
    "example": {
      "name": "C then A minor, played as block chords",
      "argv": [
        "clocks",
        "chords-from-clip",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "chords-from-parts",
    "method": "clocks.chordsFromParts",
    "summary": "Write a clock's chords from what its parts play together.",
    "description": "For a song whose parts were played or drawn before any chord was written. Reads the notes of every pitched part on the clock together (MIDI clips that are not muted, on MIDI tracks without a drum rack, as they are heard with loops unrolled) and writes a chart by the bar: in each bar the chord that covers most of what sounds, so a bass line and a pad two tracks apart make their chord and passing notes or a walking bass do not write chords of their own. A bar gets two chords when its halves plainly differ, and a bar with fewer than three note names keeps the chord before it. The chart is as good as what is played: a voicing without its root is named from the notes that are there. The chords replace those over the bars the parts cover; chords before and after stay. One undo step. With the chords on the lane, every chord tool works on the song: `clips.fromChords`, `clocks.chordNumerals`, `clocks.fitParts`. For the chords of one clip exactly as played, use `clocks.chordsFromClip`.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      }
    ],
    "example": {
      "name": "A bass note and two notes above it make a chord",
      "argv": [
        "clocks",
        "chords-from-parts",
        "b"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "key-from-parts",
    "method": "clocks.keyFromParts",
    "summary": "Guess a clock's key from what its parts play together and set it.",
    "description": "The guess of `clocks.keyFromClip` made from every pitched part on the clock at once (MIDI clips that are not muted, on MIDI tracks without a drum rack, as they are heard with loops unrolled): how long each note name sounds across the parts is weighed against the usual weight of notes in every major and minor key, and the best fit becomes the clock's key, as `clocks.setKey` would set it. One part alone often says too little (a bass line on two notes, a riff on three); together the parts usually name the key. A relative major and minor share their notes, so check the guess by ear and set the other with `clocks.setKey` when it is wrong. One undo step. Refused when the parts hold notes of fewer than three different names. A good first call on a song that came in as MIDI without a key, before `clocks.chordsFromParts` and `clocks.chordNumerals`.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      }
    ],
    "example": {
      "name": "A bass on E and A under a tune on the white keys reads as A minor",
      "argv": [
        "clocks",
        "key-from-parts",
        "a"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "key-from-chords",
    "method": "clocks.keyFromChords",
    "summary": "Guess a clock's key from its chords and set it.",
    "description": "The guess of `clocks.keyFromParts` made from the chord lane, for a song that has a chart and no notes yet: every chord's tones count for as long as the chord lasts, its root twice and the first and last chord twice again, and the best fit among the major and minor keys becomes the clock's key, as `clocks.setKey` would set it. A relative major and minor share their notes; of those two the one the song opens on wins (a chart that starts on Am reads as A minor, one that starts on C as C major). One undo step. Refused when the chords name fewer than three different notes. `project.fromChart` does this by itself for a chart whose first line gives no key, before the parts are written, so the melody and the review have a key to go by.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      }
    ],
    "example": {
      "name": "Am, F, C and G opening on Am read as A minor",
      "argv": [
        "clocks",
        "key-from-chords",
        "a"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "key-from-clip",
    "method": "clocks.keyFromClip",
    "summary": "Guess the key of a MIDI clip from its notes and make it the key of its track's clock.",
    "description": "Weighs how long each note name sounds in the clip (as it is heard, loops unrolled) against the usual weight of notes in every major and minor key, and sets the best fit as the key of the clock the track follows, as `clocks.setKey` would. A relative major and minor share their notes, so the guess between those two leans on which notes are held longest: check it by ear and set the other with `clocks.setKey` when it is wrong. One undo step. Refused when the clip holds notes of fewer than three different names.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      }
    ],
    "example": {
      "name": "A tune that sits on A, C and E reads as A minor",
      "argv": [
        "clocks",
        "key-from-clip",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "tempo-from-clip",
    "method": "clocks.tempoFromClip",
    "summary": "Set a clock's tempo so that an audio clip lasts a number of bars.",
    "description": "The way to start a song from a loop: say how many bars the audio clip is, and the clock its track follows gets the tempo at which that is true (bars of the meter where the clip starts). A clip that follows the tempo is given the new tempo as its source tempo too, so it plays at its own speed and fills the bars exactly. Refused for a clock with tempo changes or a linked clock, and when the tempo would fall outside 20 to 400 BPM. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "bars",
        "flag": "bars",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How many bars the clip is. Default 1."
      }
    ],
    "example": {
      "name": "A 1.6 second sample as one bar of 7/8",
      "argv": [
        "clocks",
        "tempo-from-clip",
        "bells",
        "c1",
        "--bars",
        "1"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "set-tempo-changes",
    "method": "clocks.setTempoChanges",
    "summary": "Set every tempo along a clock: speed-ups, slow-downs and ramps.",
    "description": "The list is complete and starts at quarter 0 with the clock's base tempo; send one entry to remove all changes. Clips stay on their quarters, so they move in time with the tempo. A linked clock takes its tempo from its parent, so it is refused until unlinked. One undo step.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "tempos",
        "flag": "tempos",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "Every tempo, the first at quarter 0."
      }
    ],
    "example": {
      "name": "Ramp clock a from 120 to 140 over eight bars",
      "argv": [
        "clocks",
        "set-tempo-changes",
        "a",
        "[{\"at\":0,\"bpm\":120,\"ramp\":true},{\"at\":32,\"bpm\":140}]"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "slow-ending",
    "method": "clocks.slowEnding",
    "summary": "Slow the tempo down over the last bars of the song.",
    "description": "A ritardando for the ending: over the last `bars` bars before the end of the clock's last clip the tempo falls in a straight line to `to` percent of what it is where the slowing starts. It is written as two tempo changes (a ramp), to see and edit with `clocks.setTempoChanges`; clips stay on their quarters and take longer to play. It goes well after `clips.addEnding`, so the held chord arrives late and stays. Refused for a linked clock, for a clock nothing plays on, and when the tempo already changes in or after those bars (take those changes out first, which is also how to undo a slowing by hand). Markers are placed in seconds, so one that lies after the start of the slowing no longer sits on its bar. One undo step.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "bars",
        "flag": "bars",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How many bars the slowing takes, counted back from the end of the last clip. Default 2."
      },
      {
        "name": "to",
        "flag": "to",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The tempo at the very end, as a percentage of the tempo where the slowing starts. Default 70."
      }
    ],
    "example": {
      "name": "The last two bars slow to 70 percent",
      "argv": [
        "clocks",
        "slow-ending",
        "a"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "set-meter-changes",
    "method": "clocks.setMeterChanges",
    "summary": "Set every meter along a clock, for odd bars and changing time signatures.",
    "description": "The list is complete and starts at bar 1 with the clock's base meter; send one entry to remove all changes. Metronome tracks and bar numbers follow it. One undo step.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      },
      {
        "name": "meters",
        "flag": "meters",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "Every meter, the first at bar 1."
      }
    ],
    "example": {
      "name": "Clock b in 4/4, with a bar of 7/8 at bar 9",
      "argv": [
        "clocks",
        "set-meter-changes",
        "b",
        "[{\"bar\":1,\"numerator\":4,\"denominator\":4},{\"bar\":9,\"numerator\":7,\"denominator\":8},{\"bar\":10,\"numerator\":4,\"denominator\":4}]"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "link",
    "method": "clocks.link",
    "summary": "Make a clock follow another clock's tempo at a ratio.",
    "description": "From the parent's next bar line, this clock's tempo is the parent's tempo times the ratio, and it stays in a fixed phase with the parent. At that moment this clock jumps forward to its own next bar line so both start a bar together. The result shows the new link straight away; clocks.get and clocks.tick show the new tempo once the link has taken effect.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock that will follow."
      },
      {
        "name": "parent",
        "flag": "parent",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock to follow. It must not be the same clock or one that already follows this clock."
      },
      {
        "name": "ratio",
        "flag": "ratio",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "This clock's tempo divided by the parent's tempo, for example 1.5 for 3:2."
      }
    ],
    "example": {
      "name": "Lock b to a at 3:4",
      "argv": [
        "clocks",
        "link",
        "b",
        "a",
        "0.75"
      ]
    }
  },
  {
    "namespace": "clocks",
    "verb": "unlink",
    "method": "clocks.unlink",
    "summary": "Stop following another clock.",
    "description": "The clock keeps its current tempo and position and becomes free. Unlinking a free clock does nothing.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clock's id."
      }
    ],
    "example": {
      "name": "Free clock b",
      "argv": [
        "clocks",
        "unlink",
        "b"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "list",
    "method": "tracks.list",
    "summary": "List every track in order, without clips and slots.",
    "params": [],
    "example": {
      "name": "List tracks",
      "argv": [
        "tracks",
        "list"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "get",
    "method": "tracks.get",
    "summary": "Read one track, with its clips and slots.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      }
    ],
    "example": {
      "name": "Read the drums",
      "argv": [
        "tracks",
        "get",
        "drums"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "add",
    "method": "tracks.add",
    "summary": "Add a track.",
    "description": "The new track goes at the end of the list. It can be added while playing. A track starts with what its kind gives it. The instrument is a plugin in slot 0, not part of the kind: a new MIDI track starts with the default instrument (the built-in synth); replace it with slots.set. A signal track starts from a track type (see signals.registerType) or, with no type, with one curve lane called value.",
    "params": [
      {
        "name": "kind",
        "flag": "kind",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track kind: audio for recording and playing audio, midi for notes into an instrument, signal for lanes sent to a port, or any installed kind's id. An unknown kind is NotFound; a kind that is turned off is InvalidValue."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "A display name. Default \"Audio N\" or \"MIDI N\"."
      },
      {
        "name": "clock",
        "flag": "clock",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The clock to follow. Default: the first clock."
      },
      {
        "name": "type",
        "flag": "type",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "For kind signal: the track type to start from."
      }
    ],
    "example": {
      "name": "Add a MIDI track on clock b",
      "argv": [
        "tracks",
        "add",
        "midi",
        "--name",
        "Lead",
        "--clock",
        "b"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "duplicate",
    "method": "tracks.duplicate",
    "summary": "Copy a track, with its sounds, settings and clips, right below it.",
    "description": "The copy has the same kind, clock, instrument, effects and MIDI effects with their settings, the same level, pan, output, sends, automation and modulators, and (unless clips is false) copies of the clips, with ids of their own. Linked clips stay linked to the ones they were copied from. It is named after the track with the next free number (\"Bass\" gives \"Bass 2\"), is not armed and not frozen, and takes one undo step. Its sounds load in the background like any slot: watch slots[].loading. MIDI learn and OSC learn mappings are not copied. With `transpose`, the copy is a double of a part: every note in its clips is moved by that many semitones (12 for an octave up), the copied clips are unlinked from the ones they came from so the two tracks can differ, and the track is named for the move (\"Lead +12\"). Only a track that plays notes can be doubled this way, not a drum track or an audio track.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track to copy."
      },
      {
        "name": "clips",
        "flag": "clips",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "False to copy the track without its clips. Default true."
      },
      {
        "name": "transpose",
        "flag": "transpose",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "Semitones to move every note of the copy by, to double a part an octave or another interval away. Needs the clips."
      }
    ],
    "example": {
      "name": "A second bells track",
      "argv": [
        "tracks",
        "duplicate",
        "bells"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "transpose",
    "method": "tracks.transpose",
    "summary": "Move every note on a track up or down.",
    "description": "A whole part in another register: every note in the track's MIDI clips moves by `semitones` (-12 for an octave down), in one undo step. The key, the chords and the other tracks stay as they are; to move the whole song use `project.transpose`, and for one clip `clips.transpose`. Linked clips on the track move once and stay linked to each other; a clip linked to one on another track is unlinked first, so the other track does not move. Notes that would leave the MIDI range stay where they are. Only a track that plays notes can be transposed, not a drum track or an audio track, and a track without notes is refused.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track whose notes to move."
      },
      {
        "name": "semitones",
        "flag": "semitones",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "How far, up (positive) or down. 12 is an octave."
      }
    ],
    "example": {
      "name": "The bells an octave down",
      "argv": [
        "tracks",
        "transpose",
        "bells",
        "-12"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "swap-clips",
    "method": "tracks.swapClips",
    "summary": "Two tracks trade their parts.",
    "description": "Every clip of one track goes to the other and the other's come back, each in the same place, so the bass line can be heard on the keys or the arpeggio on another instrument without copying anything by hand. Sounds, effects, mix strips and automation stay with their tracks; the clips keep their ids, links and names. Both tracks must follow the same clock and be of one sort (two tracks that play notes, or two drum tracks) and hold MIDI clips only. One undo step; calling it again trades them back.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "One of the two tracks."
      },
      {
        "name": "with",
        "flag": "with",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The other track."
      }
    ],
    "example": {
      "name": "The drums track's line on a new track",
      "argv": [
        "tracks",
        "swap-clips",
        "drums",
        "t3"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "remove",
    "method": "tracks.remove",
    "summary": "Remove a track and its clips.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      }
    ],
    "example": {
      "name": "Remove the bells",
      "argv": [
        "tracks",
        "remove",
        "bells"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "remove-empty",
    "method": "tracks.removeEmpty",
    "summary": "Remove every track that has no clip.",
    "description": "Tidies up after a template or a sketch: every track with no clip and no recorded take is removed, with its sounds and its mixer strip, in one undo step. Refused when no track is empty, and when every track is (then nothing is on the timeline yet and the tracks are what the project has). Tracks kept empty on purpose, such as a live input or an instrument played by hand, go too, so read `tracks.list` first when in doubt; `project.undo` brings them all back.",
    "params": [],
    "example": {
      "name": "Only the drums have a clip",
      "argv": [
        "tracks",
        "remove-empty"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "move",
    "method": "tracks.move",
    "summary": "Move a track to a new position in the list.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "index",
        "flag": "index",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The new position, from 0."
      }
    ],
    "example": {
      "name": "Put the bells first",
      "argv": [
        "tracks",
        "move",
        "bells",
        "0"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "freeze",
    "method": "tracks.freeze",
    "summary": "Freeze a track: play a render of it in place of its instrument and inserts.",
    "description": "Renders the track offline from its start, before its fader and pan, in the background (watch the track's freeze.rendering). When done the track plays the render and its instrument and inserts stop using CPU; its clips and slots are kept, and freeze.stale says when they have changed since. Signal tracks make no audio and cannot be frozen. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "tail",
        "flag": "tail",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Seconds rendered past the end of the last clip, for reverb and release tails. Default 2."
      },
      {
        "name": "seconds",
        "flag": "seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Render this many seconds from the start instead (for a track without clips, such as a drone)."
      }
    ],
    "example": {
      "name": "Freeze the bells",
      "argv": [
        "tracks",
        "freeze",
        "bells",
        "--seconds",
        "2"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "bounce",
    "method": "tracks.bounce",
    "summary": "Bounce a track in place: render it onto a new audio track and mute this one.",
    "description": "Renders like tracks.freeze, then adds an audio track right after this one holding the render, with this track's fader, pan and output, and mutes this track. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "tail",
        "flag": "tail",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Seconds rendered past the end of the last clip, for reverb and release tails. Default 2."
      },
      {
        "name": "seconds",
        "flag": "seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Render this many seconds from the start instead (for a track without clips, such as a drone)."
      }
    ],
    "example": {
      "name": "Bounce the bells",
      "argv": [
        "tracks",
        "bounce",
        "bells",
        "--seconds",
        "2"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "bounce-range",
    "method": "tracks.bounceRange",
    "summary": "Bounce part of a track in place: a time range or some clips, rendered to audio.",
    "description": "Renders the track as it sounds (instrument, MIDI effects and inserts, before the fader) over a time range, or over the extent of the named clips with only those clips playing, in the background like tracks.bounce. When done, in one undo step: the render goes on a new audio track after this one (same fader, pan and output), or on this track, rendered without its inserts since it then plays through them; and the source inside the range is cut out at the range's edges and muted (default), kept, or deleted. On the same track muted source moves to a lane of its own, like an old take.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "from",
        "flag": "from",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Range start in seconds from the start of the timeline. With `to`; leave both out to use the clips' extent."
      },
      {
        "name": "to",
        "flag": "to",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Range end in seconds."
      },
      {
        "name": "clips",
        "flag": "clips",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Only these clips play in the render and are muted, kept or deleted after it. Default: every clip."
      },
      {
        "name": "target",
        "flag": "target",
        "required": false,
        "positional": false,
        "enum": [
          "new",
          "same"
        ],
        "description": "Where the render goes: a new audio track (`new`) or this track (`same`)."
      },
      {
        "name": "source",
        "flag": "source",
        "required": false,
        "positional": false,
        "enum": [
          "mute",
          "keep",
          "delete"
        ],
        "description": "What happens to the source inside the range. `keep` is refused with target `same`, which would play it twice."
      },
      {
        "name": "tail",
        "flag": "tail",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Seconds rendered past the range, for reverb and release tails. Default 0."
      }
    ],
    "example": {
      "name": "Bounce the bells' first two seconds",
      "argv": [
        "tracks",
        "bounce-range",
        "bells",
        "--from",
        "0",
        "--to",
        "2"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "unfreeze",
    "method": "tracks.unfreeze",
    "summary": "Unfreeze a track, or stop a freeze or bounce that is rendering.",
    "description": "The track plays its own clips through its instrument and inserts again. The render's file stays in the project's audio folder, so undo can bring it back. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      }
    ],
    "example": {
      "name": "Unfreeze the bells",
      "argv": [
        "tracks",
        "unfreeze",
        "bells"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "update",
    "method": "tracks.update",
    "summary": "Change a track's settings.",
    "description": "Only the settings you pass change.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Display name."
      },
      {
        "name": "clock",
        "flag": "clock",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The clock to follow."
      },
      {
        "name": "gain",
        "flag": "gain",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Linear gain, 1 for unity."
      },
      {
        "name": "pan",
        "flag": "pan",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "-1 for left, 0 for centre, 1 for right."
      },
      {
        "name": "muted",
        "flag": "muted",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "True to silence the track."
      },
      {
        "name": "solo",
        "flag": "solo",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "True to solo the track."
      },
      {
        "name": "armed",
        "flag": "armed",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "True to record into this track when recording starts."
      },
      {
        "name": "monitor",
        "flag": "monitor",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "off",
          "auto",
          "on"
        ],
        "description": "When to hear the track's input: off, auto (while armed) or on."
      },
      {
        "name": "player",
        "flag": "player",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "stretch",
          "varispeed"
        ],
        "description": "How the track plays audio clips that follow the tempo: stretch (pitch kept) or varispeed (pitch follows speed, like tape)."
      },
      {
        "name": "swing",
        "flag": "swing",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Swing on the track's MIDI clips: every second step of swingGrid plays late. 0 is straight, 0.333 puts the late step on the triplet, 0.75 is the most."
      },
      {
        "name": "swingGrid",
        "flag": "swing-grid",
        "required": false,
        "positional": false,
        "type": "number",
        "enum": [
          0.5,
          0.25
        ],
        "description": "The step swing works on, in quarters: 0.5 (eighths, the default) or 0.25 (sixteenths)."
      },
      {
        "name": "mpeBendRange",
        "flag": "mpe-bend-range",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "MPE: how many semitones a full pitch bend is on the channels of notes with their own expression (2 to 16). 48 is the MPE default; set it to what the instrument or controller uses. The track tells the instrument (RPN 0 on those channels) when it changes and when play starts."
      },
      {
        "name": "colour",
        "flag": "colour",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "The track's own colour: 0 to 5, one of the theme's six, or -1 to go back to its kind's colour. Tints the track's bar and its clips."
      }
    ],
    "example": {
      "name": "Mute the bells",
      "argv": [
        "tracks",
        "update",
        "bells",
        "--muted"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "spread-pans",
    "method": "tracks.spreadPans",
    "summary": "Pan the tracks apart for a first stereo picture.",
    "description": "A sketch with every part in the middle sounds crowded. This puts the tracks named (every track when `tracks` is left out) left and right turn about, the first ones nearest the middle (with an odd number the first stays in it) and the last at `width`, and brings the parts that belong in the middle back to it: drum tracks, the bass (a track named for one, or a MIDI track whose notes lie low), and tracks named Kick, Snare, Lead, Vox, Vocal or Voice. Signal tracks are passed over. It sets each track's `pan`, as `tracks.update` does, in one undo step, and returns the tracks whose pan changed; an empty list means they were already there. It is a starting point to adjust by ear, not a mix.",
    "params": [
      {
        "name": "tracks",
        "flag": "tracks",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "The tracks to place. Default: every track."
      },
      {
        "name": "width",
        "flag": "width",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "How far out the outermost tracks go: 1 is hard left and right. Default 0.6."
      }
    ],
    "example": {
      "name": "Two keyboards either side of the drums",
      "argv": [
        "tracks",
        "spread-pans",
        "--width",
        "0.5"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "instruments-by-name",
    "method": "tracks.instrumentsByName",
    "summary": "Give each track that still plays the default instrument one that fits its name",
    "description": "Looks at the name of every track that holds MIDI and still plays the instrument a new track starts with (or has an empty instrument slot), and loads an installed instrument that fits it: Bass gets the bass guitar, Upright bass the upright, Piano the piano, Keys or Rhodes the electric piano, Organ, Guitar, Strings or Pad, Cello, Flute, Sax, Brass or Horns, Choir, Lead or Melody, Bells, Marimba or Vibes and so on; a track named after any installed instrument gets that one, and one named Drums, Kit or Beat gets the Drum Machine. Whole words count, in any case. Only instruments this build can load are picked. Tracks whose instrument somebody already chose are left alone unless `replace` is true; tracks whose name says nothing are left alone always. One undo step (\"Instruments by name\"), none when nothing changes. Useful after importing a MIDI file, or before `project.fromChart` on tracks just added and named.",
    "params": [
      {
        "name": "tracks",
        "flag": "tracks",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "The tracks to look at. Default: every track."
      },
      {
        "name": "replace",
        "flag": "replace",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Also change tracks whose instrument is not the default one."
      },
      {
        "name": "apply",
        "flag": "apply",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "False only looks: the result lists what would be chosen and nothing changes."
      }
    ],
    "example": {
      "name": "A track named Drums gets the Drum Machine",
      "argv": [
        "tracks",
        "instruments-by-name",
        "--tracks",
        "[\"t3\"]"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "effects-by-name",
    "method": "tracks.effectsByName",
    "summary": "Give each track without effects a first effect chain that fits its name",
    "description": "Looks at the name of every track that holds MIDI and has no effect after its instrument yet, and loads one of the rack presets that come with Signalbox (`racks.presets`) into the slot after the instrument: a track named Drums, Kit or Beat gets Glue (a compressor and an EQ), Lead, Melody, Solo, Vocal, Flute, Sax, Bells or Kalimba gets Space (an echo into a reverb), Pad, Strings, Choir, Organ, Keys or Synth gets Wide beside dry (a chorused copy with its own reverb beside the sound), Electric guitar or Lead guitar gets Crunch, Bass or Sub gets Low end (a compressor into a bass enhancer), and Piano, Guitar, Acoustic or Harp gets Room (a short reverb). The first of these that fits wins, so a bass guitar gets Low end. Tracks whose name says nothing stay dry. Whole words count, in any case. Each chain arrives with its macros, so one or two knobs (its macros, in `racks.get`) take it further or pull it back. A track that already has an effect is left alone. One undo step (\"Effects by name\"), none when nothing changes; `slot.changed` follows for each track that got a chain. The presets are built from Faust effects: a build without Faust picks nothing. Useful after `tracks.instrumentsByName`, when a sketch has its sounds and is still dry.",
    "params": [
      {
        "name": "tracks",
        "flag": "tracks",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "The tracks to look at. Default: every track."
      },
      {
        "name": "apply",
        "flag": "apply",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "False only looks: the result lists what would be chosen and nothing changes."
      }
    ],
    "example": {
      "name": "A track whose name says nothing stays dry",
      "argv": [
        "tracks",
        "effects-by-name",
        "--tracks",
        "[\"drums\"]"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "rough-levels",
    "method": "tracks.roughLevels",
    "summary": "Set a first balance of the tracks by what each part is.",
    "description": "A sketch whose faders nobody has touched has every part equally loud. This sets each track's `gain`, as `tracks.update` does, by its `role`: drum tracks (a trigger track, a track with the Drum Machine, or one named Kick, Snare, Drums, Kit, Perc or Beat) at 0.8, the `bass` (a track named Bass or Sub, or a MIDI track whose notes lie low) and the `lead` (a track named Lead, Vox, Vocal, Voice, Melody or Solo) at 0.7, and every other track with clips, the `support`, at 0.5. Tracks named in `tracks` only, or every track; signal tracks and tracks without clips are passed over. One undo step. It returns the tracks whose gain changed; an empty list means they were already there. It goes by names and notes and does not listen: it is a place to start mixing from, not a mix. `tracks.spreadPans` is its companion for left and right. In the app it is Set rough levels by part on a track header's menu. Refused when fewer than two tracks have clips.",
    "params": [
      {
        "name": "tracks",
        "flag": "tracks",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "The tracks to balance. Default: every track."
      }
    ],
    "example": {
      "name": "The keys step back behind the drums",
      "argv": [
        "tracks",
        "rough-levels"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "level-by-listening",
    "method": "tracks.levelByListening",
    "summary": "Set the balance of the tracks by listening to the song.",
    "description": "`tracks.roughLevels` guesses a balance from names and notes; this one hears it. The song is rendered in the background, faster than it plays and without a sound, and each track's loudness is measured before its fader over the stretches where it plays. When the render ends the faders (`gain`, as `tracks.update` sets it) are put so the parts sit as the rough levels mean them to, whatever each instrument's own loudness: drums in front, the `bass` and the `lead` just under them, the `support` further back, in the ratios 0.8, 0.7 and 0.5. The track that needs the most fader ends at 0.8 and the others come down under it. Tracks named in `tracks` only, or every track; muted tracks, tracks that stay silent, signal tracks and tracks without clips are left alone, and solo is ignored. The call returns at once with `running` true: wait for the `tracks.listening` event that says `finished`, or ask `tracks.listening` until it does, which then lists what was heard and where each fader went. The faders move in one undo step (\"Levels by listening\") and `track.changed` is sent for each when the listen ends; a second listen of the same song moves nothing. With `marker` only that section is heard, which is quicker and balances the tracks as they sound there (a chorus, where everyone plays, says more than a whole song with a long quiet intro); tracks without a clip in the section keep their faders. In the app it is Set levels by listening on a track header's menu, and Set levels by listening to this section on a marker's. Refused when fewer than two tracks have clips, and while an export or another listen runs.",
    "params": [
      {
        "name": "tracks",
        "flag": "tracks",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "The tracks to balance against each other. Default: every track."
      },
      {
        "name": "marker",
        "flag": "marker",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Listen to this marker's section only (to its end marker, the next marker or the end of the song). The tracks with clips there are balanced as they sound in it. Default: the whole song."
      }
    ],
    "example": {
      "name": "A listen begins",
      "argv": [
        "tracks",
        "level-by-listening"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "listening",
    "method": "tracks.listening",
    "summary": "Get the progress and the result of the current or last listen for levels.",
    "description": "What `tracks.levelByListening` is doing or did: `running` with its `progress` while the song is rendered, then `finished` with the `tracks` that were heard, each with its `role`, its `loudness` before the fader, the `gain` its fader was put at and whether that `changed` it. `error` says why a listen ended without a balance (fewer than two tracks made a sound).",
    "params": [],
    "example": {
      "name": "No listen yet",
      "argv": [
        "tracks",
        "listening"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "set-input",
    "method": "tracks.setInput",
    "summary": "Choose a track's inputs.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "left",
        "flag": "left",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "Audio input channel from 0, or -1 for none."
      },
      {
        "name": "right",
        "flag": "right",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "Second channel for a stereo input, or -1 for mono. Default -1."
      },
      {
        "name": "midi",
        "flag": "midi",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "True to take notes from the MIDI inputs. Default false."
      }
    ],
    "example": {
      "name": "Record from input 1",
      "argv": [
        "tracks",
        "set-input",
        "drums",
        "0"
      ]
    }
  },
  {
    "namespace": "slots",
    "verb": "set",
    "method": "slots.set",
    "summary": "Put an instrument or effect in a track's slot, or empty it.",
    "description": "Loading happens in the background while audio keeps playing; the old processor crossfades into the new one. The result says loading is under way; slot.changed reports when it is done, and session.error if it failed. Faust needs the \"faust\" capability, plugins the \"plugins\" capability (see session.hello). This is how every instrument (slot 0) and audio effect (slot 1 and up) is used, on any track: a new sound is a module for a slot, never a new track kind.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "0 is the instrument slot; 1 and up are the insert effects, in order. A slot past the end of the chain grows it (to at most 127), with empty slots between."
      },
      {
        "name": "kind",
        "flag": "kind",
        "required": true,
        "positional": true,
        "type": "string",
        "enum": [
          "",
          "builtin",
          "faust",
          "plugin",
          "wasm",
          "clap",
          "drums",
          "rack"
        ],
        "description": "What to load: \"builtin\" (by name: the instruments synth, sampler, click and tone, and the effect looper, see docs/LOOPER.md), \"faust\" (Faust code), \"wasm\" (a WebAssembly module, see docs/WASM.md), \"plugin\" (a VST3, Audio Unit or CLAP plugin the app's scan found, by pluginId, desktop app only), \"clap\" (a CLAP plugin by the path of its .clap file, see docs/PLUGINS.md), \"rack\" (chains of devices side by side; name \"audio\" or \"instrument\" for a new one, code for a saved one, see racks.get), or \"\" to empty the slot."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Built-in name (synth, sampler, click, tone, looper, ltc, tuner), or a display name for Faust code or a WebAssembly module."
      },
      {
        "name": "code",
        "flag": "code",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Faust source code, for kind faust; or the module's bytes in base64, for kind wasm."
      },
      {
        "name": "path",
        "flag": "path",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "A .dsp file (kind faust), a .wasm file (kind wasm), a .clap file (kind clap), or for the built-in sampler a WAV file (played at the pitch of each note) or a folder of WAV files (a kit, one file per note from 36 up; a name starting with a note number or name such as \"38 snare\" or \"D2 snare\" picks the note). Faust and WebAssembly files are reloaded when they change. Only from programs on this computer."
      },
      {
        "name": "pluginId",
        "flag": "plugin-id",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded."
      },
      {
        "name": "sandbox",
        "flag": "sandbox",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "For plugins: run it in its own process, so a crash or a hang there cannot take Signalbox down (the slot goes silent, or passes audio through for an effect, until it is loaded again). Adds no latency, a little CPU per block. Desktop app on macOS and Linux."
      }
    ],
    "example": {
      "name": "Put the synth on the drums",
      "argv": [
        "slots",
        "set",
        "drums",
        "0",
        "builtin",
        "--name",
        "synth"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "add-midi",
    "method": "clips.addMidi",
    "summary": "Add a MIDI clip to a track.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "start",
        "flag": "start",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where the clip starts, in quarters on the track's clock."
      },
      {
        "name": "length",
        "flag": "length",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Clip length in quarters."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "The notes. Default none."
      }
    ],
    "example": {
      "name": "A one-bar clip with middle C",
      "argv": [
        "clips",
        "add-midi",
        "drums",
        "0",
        "4",
        "--notes",
        "[{\"start\":0,\"length\":0.5,\"pitch\":60,\"velocity\":0.8}]"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "add-audio",
    "method": "clips.addAudio",
    "summary": "Add an audio file to a track as a clip.",
    "description": "The file is read into memory and copied into the project folder when the project is saved.",
    "localOnly": true,
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "file",
        "flag": "file",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "Path to a WAV file on this computer. Only from programs on this computer."
      },
      {
        "name": "start",
        "flag": "start",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where the clip starts, in quarters on the track's clock."
      }
    ]
  },
  {
    "namespace": "clips",
    "verb": "set-notes",
    "method": "clips.setNotes",
    "summary": "Replace a MIDI clip's notes.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The new notes."
      }
    ],
    "example": {
      "name": "Two notes",
      "argv": [
        "clips",
        "set-notes",
        "drums",
        "c1",
        "[{\"start\":0,\"length\":1,\"pitch\":62,\"velocity\":0.9},{\"start\":2,\"length\":1,\"pitch\":65,\"velocity\":0.7}]"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "quantize",
    "method": "clips.quantize",
    "summary": "Pull a MIDI clip's notes toward the grid.",
    "description": "Moves note starts (and ends, when asked) toward the nearest grid line. Grid lines count from quarter 0 of the track's clock, so a clip that starts off the grid still lands on the timeline's grid. One undo step (\"Quantize\"); nothing is recorded when no note moves. This edits the notes; a track's swing (tracks.update) only changes how they play.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "grid",
        "flag": "grid",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Quarters between grid lines: 1 is quarter notes, 0.5 eighths, 0.25 sixteenths, 0.3333 eighth triplets."
      },
      {
        "name": "strength",
        "flag": "strength",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "How far each note moves toward its line: 1 lands on it, 0.5 goes halfway."
      },
      {
        "name": "swing",
        "flag": "swing",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Every second grid line sits this share of a step late. 0 is straight; 0.3333 puts it on the triplet."
      },
      {
        "name": "ends",
        "flag": "ends",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Also move note ends to the grid. A note is never made shorter than one step."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to glide. Leave out for every note."
      }
    ],
    "example": {
      "name": "Sixteenths",
      "argv": [
        "clips",
        "quantize",
        "drums",
        "c1",
        "--grid",
        "0.25"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "glide",
    "method": "clips.glide",
    "summary": "Slide each note of a MIDI clip into the note after it.",
    "description": "Gives each note a bend of its own (note expression, MPE) over its last `glide` quarters, at most its second half, that lands on the pitch of the note that follows, the way a singer or a fretless bass joins two notes. The note that follows is the next to start among the chosen notes, as this one ends or up to a sixteenth after; of several starting together, the nearest in pitch. A note's earlier bend is replaced; notes with nothing to slide to are left alone. One undo step (\"Glide\"); nothing is recorded when no note changes.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "glide",
        "flag": "glide",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "How long the slide takes, in quarters, at the end of each note."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to strum; only these count as chords. Leave out for every note."
      }
    ],
    "example": {
      "name": "Join a three-note line",
      "argv": [
        "clips",
        "glide",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "legato",
    "method": "clips.legato",
    "summary": "Make each note of a MIDI clip last until the next one starts.",
    "description": "Sets each note's length so it ends where the next note starts (the next start after its own among the notes looked at), so a line has no gaps and no overlaps. Notes of a chord all reach the next start; the last notes keep their length. One undo step (\"Legato\"); nothing is recorded when no note changes.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on; only these count as the line. Leave out for every note."
      }
    ],
    "example": {
      "name": "Close the gaps in a line",
      "argv": [
        "clips",
        "legato",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "from-chords",
    "method": "clips.fromChords",
    "summary": "Write the chords along a track's clock into a new MIDI clip on the track.",
    "description": "Turns the chord lane into something to hear and edit. `part` picks what is written: `chords` plays every tone of each chord in one register (F3 up to E4), so one chord leads to the next with little movement; `bass` plays the root, or the bass note of a slash chord, low; `arpeggio` plays the tones from middle C up, one after another in eighths. Five more give the part a rhythm, counted from where each chord starts: `stabs` plays the chord short on every quarter, `offbeat` on the eighth between quarters, `strum` strums it like a rhythm guitar (down on beats 1, 2 and 4 of each four quarters counted from the bar line, up on the eighths between: down, down up, up down up; the up strokes are softer and take the top three notes, and each stroke is spread a little from note to note), `bassEighths` the bass note in eighths, `bassFifths` the bass note and the fifth above it turn about, in quarters, `bassOctaves` the bass note in eighths, low on each quarter and an octave up on the eighth after it, and `bassWalk` walks up the chord in quarters (root, third, fifth, then its seventh or sixth) and steps to a semitone from the next chord's bass note on the last quarter before it. In 6/8, 9/8 and 12/8, where the beat is a dotted quarter, these parts count in those beats: `stabs`, `bassFifths` and `bassWalk` land on each beat, `offbeat` and the upper octave of `bassOctaves` on the two eighths after it, and `strum` goes down on each beat and up on its last eighth; the `melody` uses rhythms of dotted beats. `melody` sketches a tune above the chords in four-bar phrases: long notes on tones of the chord, short ones stepping between them through the clock's key (through the chord when there is no key), and each phrase ending on its chord's root; the same chords always give the same tune, so treat it as a first draft to edit. `bassKick` locks the bass to the kick drum: a bass note of the chord in force on every kick (note 36 or 35) that the drum tracks on the same clock play in the stretch, each held until the next kick or for a quarter; it is refused when no kick plays there. `pedal` holds one low note under every chord, the note a bass or an organ keeps while the harmony moves above it: the first note of the clock's key, or the root of the first chord when the clock has no key, struck again where each chord starts. `line` writes one long note a chord, the slow inner line a string or pad voice plays: the chord's third or its seventh (the sixth or the fifth when it has no seventh), whichever is nearest the note before, so it moves by a step or holds a shared tone (Dm7 G7 Cmaj7 gives F, F, E). `answer` writes an answering line: wherever the highest other pitched part on the clock rests for a quarter or more after its first note, or holds one note for close to two quarters or longer (then from an eighth after that note starts), a short phrase of up to four eighth notes climbs the chord in force from G3 and holds its last note, leaving an eighth free before that part comes back in; it is refused when no other part plays in the stretch or when that part never rests for a beat or holds a long note. `harmony` writes a second voice under that same highest part: a note for each of its notes, with the same start and length, on the nearest tone of the chord in force a minor third to a major sixth below, a little softer; it is refused when no other part plays in the stretch. A chord that lasts longer than a bar is played again at each bar, and a stretch with no chord stays empty. The clip is named after the part and takes one undo step. The notes are ordinary notes: change them, or run the other note tools on them.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track that holds MIDI clips. The chords are those of its clock."
      },
      {
        "name": "part",
        "flag": "part",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "chords",
          "bass",
          "arpeggio",
          "stabs",
          "offbeat",
          "bassEighths",
          "bassFifths",
          "bassWalk",
          "melody",
          "line",
          "bassKick",
          "pedal",
          "bassOctaves",
          "strum",
          "answer",
          "harmony",
          "afterbeats"
        ],
        "description": "What to write. Default chords. `afterbeats` plays the chord short on every beat of the bar but the first, the answer to a bass on the one (a waltz's chords)."
      },
      {
        "name": "from",
        "flag": "from",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Where the clip starts, in quarters of the track's clock. Default: the first chord."
      },
      {
        "name": "to",
        "flag": "to",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Where it ends. Default: the end of the bar the last chord starts in."
      },
      {
        "name": "variation",
        "flag": "variation",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "For the `melody` part: which of eight tunes to write over the same chords. 0 is the first; the others start from another note, order the bars' rhythms differently or turn the phrases the other way. For the `arpeggio` part: the shape, 0 up (the default), 1 down, 2 up and down, 3 broken (low, top, middle, top), 4 up in sixteenths, 5 up over two octaves; 6 and 7 are 0 and 1 again. Other parts ignore it."
      }
    ],
    "example": {
      "name": "A bass line under two bars of chords",
      "argv": [
        "clips",
        "from-chords",
        "drums",
        "--part",
        "bass"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "parts-from-chords",
    "method": "clips.partsFromChords",
    "summary": "Write a part from a clock's chords on every empty track that follows it.",
    "description": "A chord chart to a playable sketch in one call, and one undo step. Among the tracks that follow the clock and hold MIDI clips, each one with no clip in the stretch gets a part: the track with `bass` in its name a bass line of roots and fifths (`bassFifths`), the other pitched tracks a part each by name (Keys, Piano or Chords block `chords`, or a Pad, Organ, Strings or Choir when no such track is there; Arp, Pluck, Harp or Kalimba an `arpeggio`; Lead, Melody, Flute or Voice a `melody` sketch; Guitar, Strum, Ukulele or Banjo strummed chords (`strum`); a Pad, Organ, Strings or Choir beside a chord track a slow `line`), and up to three tracks whose names say nothing the chords, arpeggio and melody still free, in track order, and the first drum track (a trigger track, a MIDI track with the Drum Machine, or one with Drum, Kit, Perc or Beat in its name) a stock beat as a pattern clip (`beat`; the Backbeat unless `beat` names another). A track that already has a clip in the stretch is left alone, so calling it again fills only what is still empty. The parts are those of `clips.fromChords`; the clips are ordinary clips to edit afterwards.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The clock whose chords to write. Default: the first clock."
      },
      {
        "name": "from",
        "flag": "from",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Where the clips start, in quarters of the clock. Default: the first chord."
      },
      {
        "name": "to",
        "flag": "to",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Where they end. Default: the end of the bar the last chord starts in."
      },
      {
        "name": "beat",
        "flag": "beat",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The stock beat for the drum track, by name in any case: Four on the floor, Backbeat, Half-time, Boom bap, Shuffle, Breakbeat, Trap, Bossa nova, One drop, Disco, Dembow, Motown, Two-step, Twelve-eight or Ride swing. Default: Backbeat. An unknown name is refused and the error lists the names."
      },
      {
        "name": "style",
        "flag": "style",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "rock",
          "ballad",
          "disco",
          "reggae",
          "bossa",
          "swing",
          "house",
          "hiphop",
          "shuffle",
          "motown",
          "funk",
          "reggaeton",
          "trap",
          "waltz",
          "sixeight",
          "twelveeight",
          "fivefour",
          "seveneight"
        ],
        "description": "A feel for the whole band: it picks the beat (unless `beat` names one), what the chord player does and how the bass moves. `rock` (the default) is a backbeat, held chords and a bass on roots and fifths; `ballad` a half-time beat, held chords and held roots (`bass`); `disco` the disco beat, chords on the offbeats (`offbeat`) and a bass in octaves (`bassOctaves`); `reggae` a one drop, offbeat chords and held roots; `bossa` a bossa nova beat, a chord on every beat (`stabs`) and roots and fifths; `swing` the ride swing beat, a chord on every beat and a walking bass (`bassWalk`). Four more pair a beat that was already there with parts that suit it: `house` (four on the floor, offbeat chords, a bass in octaves), `hiphop` (boom bap, held chords, held roots), `shuffle` (the shuffle beat, a chord on every beat, a walking bass) and `motown` (the Motown beat, a chord on every beat, roots and fifths). Three more: `funk` (a Funk beat with sixteenth hats, a chord on every beat, a bass in octaves), `reggaeton` (the Dembow beat, offbeat chords, held roots) and `trap` (the Trap beat, held chords, held roots). `waltz` is the one style in three: the Waltz beat, the chord on beats two and three (`afterbeats`) and the root on one. `sixeight` is the style for 6/8: the Six eight beat (kick on one, snare on four), the chord rolled in eighths (`arpeggio`) and the root on one. `twelveeight` is the slow blues in 12/8: the Slow blues beat, the chord rolled in eighths and the root on one. `fivefour` is for 5/4: the Five four beat (three beats and two), the chord short on every beat (`stabs`) and the root on one. `seveneight` is for 7/8: the Seven eight beat (two, two and three eighths), the chord rolled in eighths and the root on one. All five are refused on a clock in another meter, and the other styles are refused in theirs. It is for a clock in 3/4 and is refused elsewhere. The other parts (arpeggio, melody, strum, line) are the same in every style."
      }
    ],
    "example": {
      "name": "A beat under two bars of chords",
      "argv": [
        "clips",
        "parts-from-chords",
        "--clock",
        "a"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "add-ending",
    "method": "clips.addEnding",
    "summary": "End the song: one last held chord on every track that plays.",
    "description": "A sketch that just stops sounds unfinished. This writes an ending at the bar line after the last MIDI clip on the clock: every track that follows the clock and has MIDI clips gets one more clip, `bars` long. Pitched tracks strike the home chord once and hold it (`chord`), a part whose notes lie low holds the chord's root (`bass`), and drum tracks (trigger tracks, tracks with the Drum Machine, and tracks with Drum, Kit, Perc or Beat in their name) play one kick with a crash on the downbeat (`hit`, a pattern clip one bar long). The home chord is the tonic chord of the clock's key at that place; without a key it is the first chord on the chord lane. One undo step. The clips are named Ending and are ordinary clips to edit.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The clock whose tracks get the ending. Default: the first clock."
      },
      {
        "name": "bars",
        "flag": "bars",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How long the last chord is held. Default 2."
      }
    ],
    "example": {
      "name": "A last kick and a held C chord after two bars",
      "argv": [
        "clips",
        "add-ending",
        "--clock",
        "a"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "add-count-in",
    "method": "clips.addCountIn",
    "summary": "Start the song with a count-in on the drum track.",
    "description": "One or two bars of the clock's first meter are inserted at the very start, so every clip, marker, chord, key change and automation point of the project moves later by that much, and the first drum track on the clock (a trigger track, a MIDI track with the Drum Machine, or one with Drum, Kit, Perc or Beat in its name) gets a clip named `Count-in` there, written as a pattern: rim clicks on every beat, or over two bars on every other beat and then on every beat (\"one, two, one two three four\"). The beats are the meter's own: three in 3/4, seven eighths in 7/8, the dotted beats of 9/8 and 12/8; in 6/8 one bar counts the six eighths and two bars the two dotted beats, then the eighths. It is an ordinary pattern clip to edit or mute afterwards. Refused when the clock has no drum track. One undo step.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The clock whose drum track counts in. Default: the first clock."
      },
      {
        "name": "bars",
        "flag": "bars",
        "required": false,
        "positional": false,
        "type": "integer",
        "enum": [
          1,
          2
        ],
        "description": "1 (the default) or 2 bars."
      }
    ],
    "example": {
      "name": "A bar of clicks before the song",
      "argv": [
        "clips",
        "add-count-in",
        "--clock",
        "a"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "transpose",
    "method": "clips.transpose",
    "summary": "Move the notes of a MIDI clip up or down.",
    "description": "Moves each note steps up (down when negative). A step is a semitone, or with inKey the next note of the key the track's clock is in where the clip starts (clocks.setKey); a note outside the key then counts from the key's nearest note, so a line moved in key stays in key. A note that would leave the 128 MIDI notes stays where it is. One undo step (\"Transpose\"); nothing is recorded when no note changes.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "steps",
        "flag": "steps",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "How far: semitones, or steps of the key with inKey. 12 is an octave up, -12 an octave down (7 and -7 with inKey in a seven-note scale)."
      },
      {
        "name": "inKey",
        "flag": "in-key",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "True to move by steps of the clock's key where the clip starts. InvalidValue when the clock has no key there. Default false."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "Up an octave",
      "argv": [
        "clips",
        "transpose",
        "drums",
        "c1",
        "12"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "mirror",
    "method": "clips.mirror",
    "summary": "Play a MIDI clip's notes backwards, or turn them upside down.",
    "description": "With axis `time` the notes play backwards within the stretch they cover, from the first start to the last end; each keeps its length, and a note's own expression runs backwards with it. With axis `pitch` the line turns upside down around the middle of its lowest and highest notes, so it stays in the same range. One undo step (\"Reverse\" or \"Invert\"). Returns how many notes changed and the clip.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "axis",
        "flag": "axis",
        "required": true,
        "positional": true,
        "type": "string",
        "enum": [
          "time",
          "pitch"
        ],
        "description": "`time` to reverse, `pitch` to invert."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "Backwards",
      "argv": [
        "clips",
        "mirror",
        "drums",
        "c1",
        "time"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "divide-notes",
    "method": "clips.divideNotes",
    "summary": "Divide a MIDI clip's notes into equal parts.",
    "description": "Each note becomes `parts` notes of equal length filling the same time, so a held hi-hat becomes a roll and a long chord becomes a pulse. The pieces keep the note's pitch, velocity and chance; a note's own expression is dropped. A note whose pieces would be shorter than 1/64 of a quarter is left whole. Indices of notes change afterwards: read them from the returned clip. One undo step (\"Divide notes\").",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "parts",
        "flag": "parts",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How many notes each becomes. 2 when left out."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "The second note into four",
      "argv": [
        "clips",
        "divide-notes",
        "drums",
        "c1",
        "--parts",
        "4",
        "--notes",
        "[1]"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "join-notes",
    "method": "clips.joinNotes",
    "summary": "Join a MIDI clip's touching notes of the same pitch into one.",
    "description": "Notes of one pitch that touch or overlap become a single note from the first start to the last end, with the first one's velocity, chance and expression. It undoes `clips.divideNotes` and clears doubled notes left by recording over a part. Indices of notes change afterwards: read them from the returned clip. One undo step (\"Join notes\").",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "Two touching notes become one",
      "argv": [
        "clips",
        "join-notes",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "keep-line",
    "method": "clips.keepLine",
    "summary": "Keep only the top or the bottom line of a MIDI clip's notes.",
    "description": "Takes one line out of a part played in chords: the top line is the melody, the bottom line the bass. A note goes when another of the notes worked on sounds together with it and is higher (`top`) or lower (`bottom`); notes sounding alone stay. Duplicate the clip to another track first to give the line an instrument of its own and keep the chords. Indices of notes change afterwards: read them from the returned clip. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "line",
        "flag": "line",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "top",
          "bottom"
        ],
        "description": "Which line stays. Default `top`."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "The melody over two chords",
      "argv": [
        "clips",
        "keep-line",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "thin",
    "method": "clips.thin",
    "summary": "Thin a MIDI clip's notes out: every other one, or only those on the beat.",
    "description": "`everyOther` takes the notes (or `notes`) place by place, where notes starting within 1/64 of a quarter of each other are one place so a chord stays whole, and removes every second place; the first stays. `onBeats` removes every note that does not start within 1/32 of a whole quarter of the track's clock. `oddBars` keeps the notes that start in the first, third, fifth bar counted from the clip's start (in bars of the meter there) and `evenBars` those in the bars between: two copies of a part thinned the two ways, on two tracks, answer each other. Use it for a sparser copy of a busy part: a breakdown, a half-time hat. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "keep",
        "flag": "keep",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "everyOther",
          "onBeats",
          "oddBars",
          "evenBars"
        ],
        "description": "What stays. Default `everyOther`."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "Eighths become quarters",
      "argv": [
        "clips",
        "thin",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "fold-notes",
    "method": "clips.foldNotes",
    "summary": "Bring a MIDI clip's notes into a range of pitches by octaves.",
    "description": "Each note (or each of `notes`) below `low` goes up by octaves until it is in the range, and each above `high` comes down; notes inside it stay. The note names do not change, so a part written for one instrument fits another: a bass line folded into 28 to 43 (E1 to G2), a tune folded into a kalimba's two octaves. The range has to span 11 semitones or more so every note name has a place. One undo step. Middle C is 60.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "low",
        "flag": "low",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The lowest pitch of the range, as a MIDI note number."
      },
      {
        "name": "high",
        "flag": "high",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The highest pitch of the range, 11 or more above `low`."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "A line that wanders comes into the bass register",
      "argv": [
        "clips",
        "fold-notes",
        "drums",
        "c1",
        "28",
        "43"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "apply-rhythm",
    "method": "clips.applyRhythm",
    "summary": "Play a MIDI clip in the rhythm of another clip.",
    "description": "The clip keeps its pitches where they sound and takes its note starts, lengths and velocities from the clip named in `rhythm`: these chords in that groove. The rhythm clip is read as it is heard (loops unrolled) and repeated end to end over this clip's length; its notes that start together count as one place, with the longest length and the loudest velocity among them. At each place the pitches sounding in this clip there are played; in a gap, those that started last before it. The rhythm clip can be on any track, so a drum clip gives its hits and a bass line its pushes, and it is not changed. One undo step. Refused when either clip has no notes or both names are the same clip.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "rhythm",
        "flag": "rhythm",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The clip whose rhythm to take."
      }
    ],
    "example": {
      "name": "A held third played where the other clip's kick falls",
      "argv": [
        "clips",
        "apply-rhythm",
        "drums",
        "c1",
        "{\"track\":\"bells\",\"clip\":\"c2\"}"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "describe",
    "method": "clips.describe",
    "summary": "Say what a MIDI clip plays in a few facts: range, voices, grid, chords, key.",
    "description": "For a script or an agent that wants to know what a clip plays without reading every note. It looks at the notes as they are heard (a looped clip unrolled over its length) and returns how many there are, how many bars the clip lasts, the lowest and highest pitch, how many notes sound together at most (`voices`: 1 is a single line), and `grid`: the coarsest of 4, 2, 1, 0.5, 0.25 and 0.125 quarters that every note starts on, or null when the notes fit none of them (played freely, swung or in triplets). For a pitched part it adds the chords the clip plays in order (as `clocks.chordsFromClip` would write them), the key its notes point to (null when they are too few to tell) and `outsideKey`: the percent of its note time outside the key of the track's clock at the clip's start, null when the clock has no key. A clip on a drum track has `drums` true and leaves those three out (empty, null, null). `text` says the same in a sentence or two. Read-only; it never changes anything.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      }
    ],
    "example": {
      "name": "A tune with a bass note under it",
      "argv": [
        "clips",
        "describe",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "rotate",
    "method": "clips.rotate",
    "summary": "Rotate a MIDI clip's notes: all start later or earlier, and those pushed off one end come round to the other.",
    "description": "Every note (or each of `notes`) starts `by` quarters later, or earlier when `by` is negative, and a note pushed past the end of the clip's content (its loop, when it loops) comes round to the front. The pattern keeps its length and its notes while its downbeat moves: a hat pattern turned by a sixteenth, a riff that starts on its second beat. A note that would pass the end is cut there. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "by",
        "flag": "by",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Quarters to turn the notes by: positive is later, negative earlier."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "A pattern turned one quarter later",
      "argv": [
        "clips",
        "rotate",
        "drums",
        "c1",
        "1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "fit-to-chords",
    "method": "clips.fitToChords",
    "summary": "Fit a MIDI clip's notes to the chords along its track's clock.",
    "description": "Each note moves to the nearest tone of the chord in force where the note starts, on the clock the clip's track follows (ties go down; a slash chord's bass note counts as a tone). A melody or a bass line written over one progression is made to fit another this way. Notes before the first chord and under `N.C.` stay. The Scale MIDI effect does the same to notes as they are played; this writes it into the clip. One undo step. Refused when the clock has no chords.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "A line over C then F",
      "argv": [
        "clips",
        "fit-to-chords",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "turn-chords",
    "method": "clips.turnChords",
    "summary": "Chord inversion: turn the chords of a MIDI clip into their next shape up or down.",
    "description": "In each chord (notes that start within an eighth of a quarter of one another, two or more of them), `up` lifts the lowest note by octaves until it sits on top, and `down` drops the highest note under the rest: the same chord in another shape, a little higher or lower. Call it again for the next inversion. `smooth` leads one chord into the next: each note of a chord goes to the octave nearest the middle of the chord before it (the first chord stays), so the chords sit close together. `open` spreads each chord of three or more pitches by dropping the second note from the top an octave (a drop 2 voicing), and `close` gathers each chord into the octave above its lowest note; neither moves a note onto a pitch the chord already holds. Single notes stay, and so does a note that would leave the MIDI range. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "direction",
        "flag": "direction",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "up",
          "down",
          "smooth",
          "open",
          "close"
        ],
        "description": "`up`, `down`, `smooth`, `open` or `close`. Default `up`."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "C major to its first inversion; the single note stays",
      "argv": [
        "clips",
        "turn-chords",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "arpeggiate",
    "method": "clips.arpeggiate",
    "summary": "Arpeggiate: play the chords of a MIDI clip one note at a time.",
    "description": "Each chord (notes that start within an eighth of a quarter of one another, two or more pitches) is replaced by single notes, one every `step` quarters from the chord's start to where its longest note ends, going round the chord's pitches `up`, `down`, or up and back (`upDown`, the top and bottom not repeated). Each note takes the velocity of the chord's note of that pitch; note expression on the chord is dropped. Single notes stay, and so does a chord too short for two steps. The notes that stay come first in the clip's list, then the new ones in time order, so indices into the notes change. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "step",
        "flag": "step",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Quarters from one note to the next. Default 0.5, an eighth note."
      },
      {
        "name": "order",
        "flag": "order",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "up",
          "down",
          "upDown"
        ],
        "description": "`up`, `down` or `upDown`. Default `up`."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "C major as eighth notes going up; the single note stays",
      "argv": [
        "clips",
        "arpeggiate",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "harmonize",
    "method": "clips.harmonize",
    "summary": "Add a harmony: a second note with each note of a MIDI clip, a third, a sixth or an octave away.",
    "description": "For each note a new note is added that starts and ends with it, a little softer. Thirds and sixths are counted in the key of the track's clock where the clip starts, so they are major or minor as the key asks and a note outside the key counts from the scale note nearest to it; they are refused when the clock has no key there. Octaves need no key. A note whose harmony would leave the MIDI range, or that already has a note there, gets none. The new notes follow the old ones in the clip's list, so indices of the old notes hold. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "interval",
        "flag": "interval",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "thirdAbove",
          "thirdBelow",
          "sixthAbove",
          "sixthBelow",
          "octaveAbove",
          "octaveBelow"
        ],
        "description": "Default thirdAbove."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "A melody doubled an octave above",
      "argv": [
        "clips",
        "harmonize",
        "drums",
        "c1",
        "--interval",
        "octaveAbove"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "echo",
    "method": "clips.echo",
    "summary": "Echo a MIDI clip's notes: each one again and again, softer every time.",
    "description": "After each note (or each of `notes`) come `repeats` copies, `step` quarters apart, each `decay` times as loud as the one before, like a delay written into the notes so each echo can be moved or removed. A copy that would start at or after the end of the clip's content (the loop, when the clip loops) is left out, and so is one that would start where a note of its pitch already starts. The new notes follow the old ones in the list. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "step",
        "flag": "step",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Quarters between a note and its echo, and between echoes. Default 0.5, an eighth."
      },
      {
        "name": "repeats",
        "flag": "repeats",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How many echoes each note gets. Default 3."
      },
      {
        "name": "decay",
        "flag": "decay",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Each echo's loudness as a share of the one before. Default 0.6."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "A note with two echoes a quarter apart",
      "argv": [
        "clips",
        "echo",
        "drums",
        "c1",
        "--step",
        "1",
        "--repeats",
        "2",
        "--decay",
        "0.5"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "set-note-lengths",
    "method": "clips.setNoteLengths",
    "summary": "Make a MIDI clip's notes shorter or longer, or all one length.",
    "description": "Give `scale` to multiply each note's length (0.5 is staccato, 2 twice as long) or `length` to give every note that many quarters; exactly one of them. Starts stay where they are. Lengths are kept from 1/64 of a quarter up. One undo step (\"Note lengths\").",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "scale",
        "flag": "scale",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "How many times as long each note becomes."
      },
      {
        "name": "length",
        "flag": "length",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The length for every note, in quarters."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "Staccato",
      "argv": [
        "clips",
        "set-note-lengths",
        "drums",
        "c1",
        "--scale",
        "0.5"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "set-velocities",
    "method": "clips.setVelocities",
    "summary": "Make a MIDI clip's notes louder or softer, or shape them into a crescendo.",
    "description": "Without `from` and `to`, each note's velocity becomes velocity x `scale` + `offset`. With both, the notes go in a straight line from `from` at the first note to `to` at the last: a crescendo, its opposite, or one level for all when the two are equal. Velocities stay from 0.01 to 1. One undo step (\"Velocity\"). Returns how many notes changed and the clip. With `accent` the notes on the beat (or on the first beat of each bar, with `accentOn` `bar`) get louder and the rest a little softer, which gives a flat part a pulse.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "scale",
        "flag": "scale",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Multiply each velocity by this. Default 1."
      },
      {
        "name": "offset",
        "flag": "offset",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Then add this. Default 0."
      },
      {
        "name": "from",
        "flag": "from",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The velocity of the first note, for a ramp. Needs to."
      },
      {
        "name": "to",
        "flag": "to",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The velocity of the last note, for a ramp. Needs from."
      },
      {
        "name": "accent",
        "flag": "accent",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "How much louder the notes on the beat become (0 to 1 of full velocity); every other note gets half of this softer. Applied after the scale, offset or ramp."
      },
      {
        "name": "accentOn",
        "flag": "accent-on",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "beat",
          "bar"
        ],
        "description": "Which notes `accent` lifts: those on each `beat` (a quarter of the track's clock, the default) or only those on the first beat of each `bar`."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "Half as hard",
      "argv": [
        "clips",
        "set-velocities",
        "drums",
        "c1",
        "--scale",
        "0.5"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "scale-notes",
    "method": "clips.scaleNotes",
    "summary": "Play a MIDI clip's notes at half speed, double speed or anything between.",
    "description": "Makes notes last factor times as long and sit factor times as far apart: 2 is half speed, 0.5 double speed. Without notes the whole clip is stretched (its notes, controller points, length, loop and offset), so it plays the same music in factor times the time; clips after it on the lane are not moved. With notes only those move, measured from the earliest of them, and the clip grows to the next quarter that holds them if they pass its end. One undo step (\"Change speed\").",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "factor",
        "flag": "factor",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "How many times as long: 2 for half speed, 0.5 for double speed. From 1/16 to 16."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to work on. Leave out for every note."
      }
    ],
    "example": {
      "name": "Half speed",
      "argv": [
        "clips",
        "scale-notes",
        "drums",
        "c1",
        "2"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "double",
    "method": "clips.double",
    "summary": "Make a MIDI clip twice as long by writing what it plays a second time.",
    "description": "Copies the clip's notes and controller points one content length later and doubles the clip, so it sounds the same as before, twice, and the second half is there to vary: a one-bar beat becomes a two-bar beat with a different ending. The content is the clip's loop when it loops (the loop doubles; the clip grows only when it showed exactly one pass), else the part the clip shows (the clip doubles). A clip after it on the lane is pushed along. A pattern clip is refused: double its text instead. One undo step (\"Double clip\").",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      }
    ],
    "example": {
      "name": "One bar becomes two",
      "argv": [
        "clips",
        "double",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "humanize",
    "method": "clips.humanize",
    "summary": "Loosen the timing and velocity of a MIDI clip's notes.",
    "description": "Moves each note's start a little earlier or later and its velocity a little up or down, by chance, so a line drawn on the grid sounds played. Starts never go below 0 and velocities stay from 0.05 to 1. Give `seed` to get the same result every time; without it every call differs. One undo step (\"Humanize\").",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "timing",
        "flag": "timing",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The furthest a start moves, in quarters, either way. 0.02 is about ten milliseconds at 120 bpm."
      },
      {
        "name": "velocity",
        "flag": "velocity",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The furthest a velocity moves, either way."
      },
      {
        "name": "seed",
        "flag": "seed",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "A number that fixes the chance: the same seed on the same notes gives the same result."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to humanize. Leave out for every note."
      }
    ],
    "example": {
      "name": "Loosen two hits",
      "argv": [
        "clips",
        "humanize",
        "drums",
        "c1",
        "--seed",
        "7"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "strum",
    "method": "clips.strum",
    "summary": "Strum the chords of a MIDI clip.",
    "description": "Where two or more notes start together, each starts `step` quarters after the one below it (above it with `down`), the way a hand crosses the strings. The notes still end where they ended, and none is made shorter than `step`. Single notes are left alone. One undo step (\"Strum\"); nothing is recorded when there are no chords.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "step",
        "flag": "step",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Quarters between one note of a chord and the next: 0.0625 is a sixty-fourth note."
      },
      {
        "name": "down",
        "flag": "down",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Strum from the highest note down."
      },
      {
        "name": "notes",
        "flag": "notes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Indices into the clip's notes to strum; only these count as chords. Leave out for every note."
      }
    ],
    "example": {
      "name": "Strum a C major chord",
      "argv": [
        "clips",
        "strum",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "move",
    "method": "clips.move",
    "summary": "Move a clip.",
    "description": "A clip dropped inside an earlier clip on its lane lands at that clip's end. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "start",
        "flag": "start",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "New start in quarters on the track's clock."
      }
    ],
    "example": {
      "name": "Move to bar 2",
      "argv": [
        "clips",
        "move",
        "drums",
        "c1",
        "4"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "set-length",
    "method": "clips.setLength",
    "summary": "Change a MIDI clip's length.",
    "description": "Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "length",
        "flag": "length",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "New length in quarters."
      }
    ],
    "example": {
      "name": "Make it two bars",
      "argv": [
        "clips",
        "set-length",
        "drums",
        "c1",
        "8"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "remove",
    "method": "clips.remove",
    "summary": "Remove a clip.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      }
    ],
    "example": {
      "name": "Remove clip c1",
      "argv": [
        "clips",
        "remove",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "get",
    "method": "mixer.get",
    "summary": "Get the groups, the mix outputs and the delay the mix adds.",
    "params": [],
    "example": {
      "name": "The default mix",
      "argv": [
        "mixer",
        "get"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "add-bus",
    "method": "mixer.addBus",
    "summary": "Add a group with no children (a return for sends): it sums whatever is routed or sent to it and goes to the main group. Same as mixer.addGroup with kind sum.",
    "params": [
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Display name."
      }
    ],
    "example": {
      "name": "Add a reverb bus",
      "argv": [
        "mixer",
        "add-bus",
        "--name",
        "Reverb"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "remove-bus",
    "method": "mixer.removeBus",
    "summary": "Remove a group (same as mixer.removeGroup): its children move to where it went; sends to it turn off.",
    "params": [
      {
        "name": "bus",
        "flag": "bus",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The bus."
      }
    ],
    "example": {
      "name": "Remove a bus",
      "argv": [
        "mixer",
        "remove-bus",
        "g1"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "update-bus",
    "method": "mixer.updateBus",
    "summary": "Change a bus's settings. Only the settings you pass change.",
    "params": [
      {
        "name": "bus",
        "flag": "bus",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The bus."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Display name."
      },
      {
        "name": "gain",
        "flag": "gain",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Linear gain, 1 for unity."
      },
      {
        "name": "pan",
        "flag": "pan",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "-1 for left, 0 for centre, 1 for right."
      },
      {
        "name": "muted",
        "flag": "muted",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "True to silence it."
      },
      {
        "name": "clock",
        "flag": "clock",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The clock its automation follows."
      }
    ],
    "example": {
      "name": "Turn the main group down (\"master\" still names it)",
      "argv": [
        "mixer",
        "update-bus",
        "master",
        "--gain",
        "0.5"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "set-bus-slot",
    "method": "mixer.setBusSlot",
    "summary": "Put an effect in one of a bus's insert slots, or empty it.",
    "description": "Unlike track slots, bus effects load before the call returns. Faust needs the \"faust\" capability, plugins the \"plugins\" capability.",
    "params": [
      {
        "name": "bus",
        "flag": "bus",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The bus."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "0 and up, in order. A slot past the end of the chain grows it (to at most 127)."
      },
      {
        "name": "kind",
        "flag": "kind",
        "required": true,
        "positional": true,
        "type": "string",
        "enum": [
          "",
          "builtin",
          "faust",
          "plugin",
          "wasm",
          "clap",
          "drums",
          "rack"
        ],
        "description": "\"faust\", \"plugin\", \"builtin\", or \"\" to empty the slot."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "A display name, or the built-in name."
      },
      {
        "name": "code",
        "flag": "code",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Faust source code, for kind faust."
      },
      {
        "name": "path",
        "flag": "path",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "A .dsp file on this computer, for kind faust. Only from programs on this computer."
      },
      {
        "name": "pluginId",
        "flag": "plugin-id",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded."
      }
    ],
    "example": {
      "name": "Empty a slot",
      "argv": [
        "mixer",
        "set-bus-slot",
        "master",
        "0",
        ""
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "strip",
    "method": "mixer.strip",
    "summary": "Get the routing, sends and automation of a track, a bus or the master bus.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a bus id or \"master\"."
      }
    ],
    "example": {
      "name": "A track's routing",
      "argv": [
        "mixer",
        "strip",
        "drums"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "set-output",
    "method": "mixer.setOutput",
    "summary": "Send a track or group somewhere: into a group, to a pair of outputs, or nowhere. This is how strips move between groups.",
    "description": "A group cannot go into itself or into a group inside it.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track or group. (Called track for older clients; any strip id works.)"
      },
      {
        "name": "bus",
        "flag": "bus",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "Where it goes: a group id, out:1-2, out:3-4, ..., or none. (Called bus for older clients.)"
      }
    ],
    "example": {
      "name": "Route the drums to a bus",
      "argv": [
        "mixer",
        "set-output",
        "drums",
        "g1"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "set-mix-target",
    "method": "mixer.setMixTarget",
    "summary": "Choose which pair of outputs is \"the mix\": what the loudness meter measures and what export renders as the mix.",
    "params": [
      {
        "name": "output",
        "flag": "output",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "out:1-2, out:3-4, ..."
      }
    ],
    "example": {
      "name": "Measure outputs 3-4",
      "argv": [
        "mixer",
        "set-mix-target",
        "out:3-4"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "set-send",
    "method": "mixer.setSend",
    "summary": "Set one of a track's four sends: a copy of its audio at some level to a bus.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "index",
        "flag": "index",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "0 to 3."
      },
      {
        "name": "bus",
        "flag": "bus",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A sum group, or empty to turn the send off."
      },
      {
        "name": "level",
        "flag": "level",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Linear level, 1 for unity."
      },
      {
        "name": "preFader",
        "flag": "pre-fader",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "True to send before the track's gain, pan and mute. Default false."
      }
    ],
    "example": {
      "name": "Send the bells to the reverb",
      "argv": [
        "mixer",
        "set-send",
        "bells",
        "0",
        "g1",
        "--level",
        "0.5"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "set-automation",
    "method": "mixer.setAutomation",
    "summary": "Replace one automation lane of a track, a bus or the master bus.",
    "description": "Values between points ramp (bent by a point's curve) unless a point has step true. Before the first point the lane holds the first value, after the last the last value. Positions are quarters on the strip's clock (a track's own clock, or the group's clock). Any control a strip shows can have a lane (see AutomationTarget).",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a bus id or \"master\"."
      },
      {
        "name": "target",
        "flag": "target",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "What the lane moves."
      },
      {
        "name": "points",
        "flag": "points",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The points, in any order. An empty list removes the lane."
      }
    ],
    "example": {
      "name": "Fade the drums in over a bar",
      "argv": [
        "mixer",
        "set-automation",
        "drums",
        "gain",
        "[{\"quarter\":0,\"value\":0},{\"quarter\":4,\"value\":1}]"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "set-automation-enabled",
    "method": "mixer.setAutomationEnabled",
    "summary": "Turn a strip's automation on or off.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a bus id or \"master\"."
      },
      {
        "name": "enabled",
        "flag": "enabled",
        "required": true,
        "positional": true,
        "type": "boolean",
        "description": "False to ignore the automation."
      }
    ],
    "example": {
      "name": "Ignore the drums' automation",
      "argv": [
        "mixer",
        "set-automation-enabled",
        "drums",
        "false"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "parameters",
    "method": "mixer.parameters",
    "summary": "List the parameters of the instrument or effect in a slot, with their values.",
    "description": "Built-in instruments, Faust modules (their sliders, knobs and buttons) and plugins have parameters. An empty slot has none.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a bus id or \"master\"."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
      }
    ],
    "example": {
      "name": "The bells' synth parameters",
      "argv": [
        "mixer",
        "parameters",
        "bells",
        "0"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "readouts",
    "method": "mixer.readouts",
    "summary": "Read what the instrument or effect in a slot shows: its meters and positions, now.",
    "description": "Some devices show values that nobody sets: the Compressor's gain reduction, the Looper's place in its loop and the loop's length, the Tuner's note, cents and frequency. A Faust module gets one for every `hbargraph` or `vbargraph` it declares (a `[unit:dB]` in the label becomes the unit). Read it a few times a second to draw a meter. A device with nothing to show, and an empty slot, give an empty list. Plugins (AU, VST3, CLAP) have none.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a bus id or \"master\"."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
      }
    ],
    "example": {
      "name": "The bells' synth shows nothing",
      "argv": [
        "mixer",
        "readouts",
        "bells",
        "0"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "set-parameter",
    "method": "mixer.setParameter",
    "summary": "Set a parameter of the instrument or effect in a slot.",
    "description": "The value is kept with the project and set again when the slot reloads. An automation lane for the same parameter overrides it while automation is on.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a bus id or \"master\"."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
      },
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The parameter's id, from mixer.parameters."
      },
      {
        "name": "value",
        "flag": "value",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "The new value, in the parameter's range."
      }
    ],
    "example": {
      "name": "Brighten the bells",
      "argv": [
        "mixer",
        "set-parameter",
        "bells",
        "0",
        "tone",
        "0.8"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "reset-parameters",
    "method": "mixer.resetParameters",
    "summary": "Put every parameter of the instrument or effect in a slot back to its default.",
    "description": "All of the device's parameters return to the values it starts with, as one undo step. Automation lanes and pinned controls stay; a lane still overrides its parameter while automation is on. Returns the parameters as they now stand.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a bus id or \"master\"."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
      }
    ],
    "example": {
      "name": "Start the bells' synth over",
      "argv": [
        "mixer",
        "reset-parameters",
        "bells",
        "0"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "vary-parameters",
    "method": "mixer.varyParameters",
    "summary": "Move the knobs of the instrument or effect in a slot a random way from where they are.",
    "description": "Each parameter moves by at most amount of its knob's travel, up or down, as one undo step: a small amount gives a variation of the sound, 1 a new one. Left alone: parameters that pick one of a few things (switches and lists), and the ones that set how loud the device is or how much of it is heard (volume, level, gain, output, mix), so the level never jumps. With a seed the same call moves them the same way. Returns how many moved and the parameters as they now stand.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a bus id or \"master\"."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
      },
      {
        "name": "amount",
        "flag": "amount",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "How far a knob may move, as a part of its travel. Default 0.15."
      },
      {
        "name": "seed",
        "flag": "seed",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "Give one to get the same moves again; left out, every call differs."
      }
    ],
    "example": {
      "name": "A variation of the bells' synth",
      "argv": [
        "mixer",
        "vary-parameters",
        "bells",
        "0",
        "--amount",
        "0.2",
        "--seed",
        "7"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "presets",
    "method": "mixer.presets",
    "summary": "List the presets of the sound module in a slot.",
    "description": "Presets are named sets of parameter values for a Faust or WebAssembly module. A module brings its own in a NAME.presets.json file beside it, and people save more with mixer.savePreset. A slot that holds something else (a built-in, a plugin, an empty slot) has none, and canSave is false for it. Sorted by name; a saved preset hides a module's preset of the same name.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a bus id or \"master\"."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
      }
    ],
    "example": {
      "name": "A built-in synth has no presets",
      "argv": [
        "mixer",
        "presets",
        "bells",
        "0"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "apply-preset",
    "method": "mixer.applyPreset",
    "summary": "Set a slot's parameters from one of its presets.",
    "description": "Every parameter the preset names is set, and every other parameter of the module goes back to where the module starts, so a preset always gives the same sound. Values the module does not have are skipped. The whole change is one undo step. Read the new values with mixer.parameters. It can be called straight after slots.set, while the module is still loading: the values are kept with the slot and are there when the module arrives (`set` then counts the values kept). With amount under 1 the knobs go only part of the way, which makes a sound between the one you have and the preset; set then counts every parameter that was placed.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a bus id or \"master\"."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
      },
      {
        "name": "name",
        "flag": "name",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The preset's name, from mixer.presets."
      },
      {
        "name": "amount",
        "flag": "amount",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "How far to go, 0 to 1. Left out or 1: the preset itself. Less: every knob moves that part of its travel from where it is towards the preset (0.5 is halfway between the two sounds), and switches and lists change over from a half up."
      }
    ]
  },
  {
    "namespace": "mixer",
    "verb": "step-preset",
    "method": "mixer.stepPreset",
    "summary": "Move a slot to the next or the previous of its presets.",
    "description": "Applies the preset after the one the sound is on (see `current` in mixer.presets), or the one before it with by -1, going round at the ends of the list. With the knobs somewhere of their own it starts at the first preset, or at the last with by -1. One undo step, like mixer.applyPreset. Made for a button on a controller or a key: stepping through the presets of a sound while it plays. A slot without presets is not found.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a bus id or \"master\"."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
      },
      {
        "name": "by",
        "flag": "by",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "1 or left out: the next preset. -1: the previous one. Larger numbers skip that many."
      }
    ]
  },
  {
    "namespace": "mixer",
    "verb": "save-preset",
    "method": "mixer.savePreset",
    "summary": "Save a slot's parameter values as a preset.",
    "description": "Writes the current value of every parameter to a file in the presets folder of this computer (~/.signalbox/presets/MODULE/NAME.json), where every project finds it. Saving under a name that exists replaces that preset; a module's own presets are never changed, a saved one of the same name is shown instead. The name is also the file's name, so it cannot hold / \\ : * ? \" < > |.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a bus id or \"master\"."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
      },
      {
        "name": "name",
        "flag": "name",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "What to call the preset."
      }
    ]
  },
  {
    "namespace": "mixer",
    "verb": "remove-preset",
    "method": "mixer.removePreset",
    "summary": "Remove a preset someone saved.",
    "description": "Moves the preset's file to ~/.signalbox/removed, so a slip can be undone by moving it back. Presets that came with a module stay; if a saved preset was hiding one of those, the module's own shows again.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a bus id or \"master\"."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
      },
      {
        "name": "name",
        "flag": "name",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The preset's name, from mixer.presets."
      }
    ]
  },
  {
    "namespace": "export",
    "verb": "start",
    "method": "export.start",
    "summary": "Render the project to audio files: the mix, and optionally stems and chosen groups.",
    "description": "Rendering happens offline, in the background, faster than real time, while you keep playing. It renders a copy of the project as it is when you call. export.progress reports progress and the files when it is done. Only from programs on this computer.",
    "localOnly": true,
    "params": [
      {
        "name": "folder",
        "flag": "folder",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "Where the files go; created if needed."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "File name for the mix, without extension. Default \"mix\". Stems are named after it and the track or group."
      },
      {
        "name": "format",
        "flag": "format",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "wav16",
          "wav24",
          "wav32f",
          "flac16",
          "flac24"
        ],
        "description": "Default wav24."
      },
      {
        "name": "mix",
        "flag": "mix",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Write the mix outputs (mixer.setMixTarget, default out:1-2). Default true."
      },
      {
        "name": "stems",
        "flag": "stems",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Write one file per track and group, lined up with the mix. A group that is the only thing reaching the mix outputs is the mix, so it gets no stem. Default false."
      },
      {
        "name": "groups",
        "flag": "groups",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Groups to bounce, one file each, with or without stems."
      },
      {
        "name": "startSeconds",
        "flag": "start-seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Where to start. Default 0."
      },
      {
        "name": "endSeconds",
        "flag": "end-seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Where to stop. Default: the end of the last clip plus the tail."
      },
      {
        "name": "tailSeconds",
        "flag": "tail-seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Extra time after the last clip, for reverb and delay tails. Default 2."
      },
      {
        "name": "normalize",
        "flag": "normalize",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Peak for the mix in dBFS, 0 or lower (-1 is usual). One gain is worked out from the mix and used for every file, so stems still add up to it; the result's gainDb says what it was. Leave out to write the levels as they are."
      },
      {
        "name": "loudness",
        "flag": "loudness",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Integrated loudness for the mix in LUFS (-14 suits most streaming services, -16 podcasts, -23 broadcast). The mix is measured whole (ITU-R BS.1770) and one gain is used for every file, held back where it would lift the mix's highest sample over -1 dBFS, or over `normalize` when that is given too; the result's gainDb says what it was and lufs where the mix ended up. Leave out to write the levels as they are."
      }
    ],
    "example": {
      "name": "Export the mix and stems",
      "argv": [
        "export",
        "start",
        "{tmp}/bounce",
        "--stems",
        "--end-seconds",
        "1"
      ]
    }
  },
  {
    "namespace": "export",
    "verb": "measure",
    "method": "export.measure",
    "summary": "Render the mix and say how loud it is, without writing a file.",
    "description": "How loud is the song? The project is rendered offline, in the background, as `export.start` renders it, the mix is measured whole and nothing is kept: when it has finished, `export.get` (and the last `export.progress` event) has `lufs`, the integrated loudness, and `peakDb`, the highest sample, with no `files`. Streaming services play music at about -14 LUFS and turn louder songs down, so a mix far under that has room and one far over it gains nothing. `export.start` reports the same two numbers for the file it writes, and its `loudness` sets the level by them. One job at a time: refused while an export, a measurement or a listen for levels is running. `export.cancel` stops it.",
    "params": [
      {
        "name": "startSeconds",
        "flag": "start-seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Where to start. Default 0."
      },
      {
        "name": "endSeconds",
        "flag": "end-seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Where to stop. Default: the end of the last clip plus the tail."
      },
      {
        "name": "tailSeconds",
        "flag": "tail-seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Extra time after the last clip, for reverb and delay tails. Default 2."
      }
    ],
    "example": {
      "name": "Measure the first second",
      "argv": [
        "export",
        "measure",
        "--end-seconds",
        "1"
      ]
    }
  },
  {
    "namespace": "export",
    "verb": "get",
    "method": "export.get",
    "summary": "Get the progress of the current or last export.",
    "params": [],
    "example": {
      "name": "No export yet",
      "argv": [
        "export",
        "get"
      ]
    }
  },
  {
    "namespace": "export",
    "verb": "cancel",
    "method": "export.cancel",
    "summary": "Stop the export that is running. Nothing is written.",
    "params": [],
    "example": {
      "name": "Cancel a long export",
      "argv": [
        "export",
        "cancel"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "history",
    "method": "project.history",
    "summary": "List the undo history.",
    "description": "Every edit made through the app, the API or a script is a named step. Opening or starting a project empties the history.",
    "params": [],
    "example": {
      "name": "One clip added",
      "argv": [
        "project",
        "history"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "undo",
    "method": "project.undo",
    "summary": "Undo the last step, or several.",
    "description": "Takes back the newest steps of the history. Returns the history afterwards with `done`, the number of steps undone (0 when there was nothing to undo).",
    "params": [
      {
        "name": "steps",
        "flag": "steps",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How many steps. More than there are does them all."
      }
    ],
    "example": {
      "name": "Take back adding a clip",
      "argv": [
        "project",
        "undo"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "redo",
    "method": "project.redo",
    "summary": "Redo what was undone, one step or several.",
    "description": "Returns the history afterwards with `done`, the number of steps redone. A new edit after an undo empties the redo list.",
    "params": [
      {
        "name": "steps",
        "flag": "steps",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How many steps. More than there are does them all."
      }
    ],
    "example": {
      "name": "Bring back an undone clip",
      "argv": [
        "project",
        "redo"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "insert-time",
    "method": "project.insertTime",
    "summary": "Open a gap in the whole arrangement: everything from a moment on moves later.",
    "description": "Makes room for a new section. Times are seconds from the start of the timeline, so tracks on different clocks move together. A clip that an edge of the edit falls inside is cut there first. What moves: clips on every track, automation on every track and group, markers, the points and cues of signal tracks that do not loop, chords, key changes and the loop. Tempo and meter changes stay where they are, so with tempo changes after the edit a clip counted in beats can last a different time than before. One undo step. Automation holds its value across the gap, and a loop that the moment falls inside grows by the length.",
    "params": [
      {
        "name": "at",
        "flag": "at",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where the gap opens."
      },
      {
        "name": "length",
        "flag": "length",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "How long the gap is, in seconds."
      }
    ],
    "example": {
      "name": "Two seconds of room after the first second",
      "argv": [
        "project",
        "insert-time",
        "1",
        "2"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "delete-time",
    "method": "project.deleteTime",
    "summary": "Cut a stretch of time out of the whole arrangement and close the gap.",
    "description": "Removes a section. Times are seconds from the start of the timeline, so tracks on different clocks move together. A clip that an edge of the edit falls inside is cut there first. What moves: clips on every track, automation on every track and group, markers, the points and cues of signal tracks that do not loop, chords, key changes and the loop. Tempo and meter changes stay where they are, so with tempo changes after the edit a clip counted in beats can last a different time than before. One undo step. Clips, points, chords and key changes inside the stretch go, and so do markers inside it, with the cues that start at them. The chord and key that held at the end of the stretch hold from the cut on. A loop that lay inside the stretch is switched off.",
    "params": [
      {
        "name": "from",
        "flag": "from",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where the stretch starts."
      },
      {
        "name": "to",
        "flag": "to",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where it ends. After from."
      }
    ],
    "example": {
      "name": "Take out the second second",
      "argv": [
        "project",
        "delete-time",
        "1",
        "2"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "duplicate-time",
    "method": "project.duplicateTime",
    "summary": "Repeat a stretch of time right after itself, on every track.",
    "description": "Plays a section twice. Everything after the stretch moves later by its length, then the stretch is copied into the room: clips (with ids of their own; linked clips stay linked), automation, signal points, chords and key changes. Markers are not copied, and a loop around the stretch stays on the original. Times are seconds from the start of the timeline, so tracks on different clocks move together. A clip that an edge of the edit falls inside is cut there first. What moves: clips on every track, automation on every track and group, markers, the points and cues of signal tracks that do not loop, chords, key changes and the loop. Tempo and meter changes stay where they are, so with tempo changes after the edit a clip counted in beats can last a different time than before. One undo step.",
    "params": [
      {
        "name": "from",
        "flag": "from",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where the stretch starts."
      },
      {
        "name": "to",
        "flag": "to",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where it ends. After from."
      }
    ],
    "example": {
      "name": "The first two seconds twice",
      "argv": [
        "project",
        "duplicate-time",
        "0",
        "2"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "transpose",
    "method": "project.transpose",
    "summary": "Move the whole song to another key.",
    "description": "Every clock's key, key changes and chords move by `semitones`, and so do the notes of every MIDI clip on the tracks that play pitches: MIDI tracks with no drum rack in their slots. Name `tracks` to choose the tracks yourself. A pattern clip written in steps of the key (`s1 s3 s5`) follows the key; any other pattern clip becomes plain notes. A note that would leave the 128 MIDI notes stays where it is. Audio clips do not change. One undo step.",
    "params": [
      {
        "name": "semitones",
        "flag": "semitones",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "How far to move, up (positive) or down. Not 0."
      },
      {
        "name": "tracks",
        "flag": "tracks",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Move the notes on these tracks only. Default: every MIDI track without a drum rack."
      }
    ],
    "example": {
      "name": "Up a whole tone",
      "argv": [
        "project",
        "transpose",
        "2"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "humanize",
    "method": "project.humanize",
    "summary": "Loosen the timing and velocities of every part, so a sketch sounds less like a machine.",
    "description": "Parts written from the chords or drawn on the grid start exactly on time at the same few velocities. This moves the start of every note in every MIDI clip up to `timing` quarters early or late and its velocity up to `velocity` up or down, by chance, as `clips.humanize` does for one clip. Each clip gets its own chances, so parts written alike do not stay locked together; the same `seed` on the same song gives the same result. Linked clips share their notes, so one of each link is changed and the others follow; clips written as a pattern stay as written; audio clips do not change. Name `tracks` to loosen only some. One undo step; with no notes to change it returns zeros and takes none.",
    "params": [
      {
        "name": "timing",
        "flag": "timing",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The furthest a start moves, in quarters, either way. 0.02 is about ten milliseconds at 120 bpm."
      },
      {
        "name": "velocity",
        "flag": "velocity",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The furthest a velocity moves, either way."
      },
      {
        "name": "seed",
        "flag": "seed",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "A number that fixes the chance: the same seed on the same notes gives the same result."
      },
      {
        "name": "tracks",
        "flag": "tracks",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Loosen the clips on these tracks only. Default: every track."
      }
    ],
    "example": {
      "name": "Every part a little looser",
      "argv": [
        "project",
        "humanize"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "swing",
    "method": "project.swing",
    "summary": "Give every MIDI track the same swing, or make the whole song straight again.",
    "description": "Swing only sounds right when the parts agree on it. This sets the swing of every MIDI and trigger track at once, as `tracks.update {swing, swingGrid}` does for one: every second step of `grid` quarters (0.5 eighths, 0.25 sixteenths) plays `swing` of a step late. 0 is straight, a third is triplet swing, 0.75 the most. Swing changes how the notes play, not the notes, so it can be changed or taken off again at any time. Name `tracks` to set only some (of any kind). One undo step; `tracks` in the result is how many changed, and when all were there already it is 0 and no undo step is taken.",
    "params": [
      {
        "name": "swing",
        "flag": "swing",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "How late every second step plays, as a share of a step. 0 is straight."
      },
      {
        "name": "grid",
        "flag": "grid",
        "required": false,
        "positional": false,
        "type": "number",
        "enum": [
          0.5,
          0.25
        ],
        "description": "The step, in quarters: 0.5 for eighths, 0.25 for sixteenths."
      },
      {
        "name": "tracks",
        "flag": "tracks",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Set the swing on these tracks only. Default: every MIDI and trigger track."
      }
    ],
    "example": {
      "name": "A light swing on every track",
      "argv": [
        "project",
        "swing",
        "0.25"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "get",
    "method": "project.get",
    "summary": "Read the project: where it is saved, whether it has unsaved changes, and optionally the whole project document.",
    "params": [
      {
        "name": "document",
        "flag": "document",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "True to include the full project document (the same JSON as project.json on disk). Default false."
      }
    ],
    "example": {
      "name": "Read the project",
      "argv": [
        "project",
        "get"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "describe",
    "method": "project.describe",
    "summary": "Describe the whole project in a few lines of text.",
    "description": "The first call for a script or an agent that has just connected and needs to know what it is looking at. `text` says, in plain lines: each clock with its tempo, meter and key; each track with its id, kind, instrument, effects and how many clips it holds; the song's sections on the first clock with their bars, chords and the tracks that play in each (as `markers.outline` gives them); and how long the song is. The numbers beside it are the counts and the length, for a quick check without reading the text. Read-only; it never changes anything. For the details behind a line use `tracks.get`, `clocks.get`, `markers.outline` and `clocks.chordNumerals`.",
    "params": [],
    "example": {
      "name": "A short song with one clip",
      "argv": [
        "project",
        "describe"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "review",
    "method": "project.review",
    "summary": "List what stands out in the project: silent parts, missing key or chords, notes outside the key.",
    "description": "A second pair of ears for a script or an agent between edits. Each finding has a `kind`, a line of `text`, the ids it is about and the `method` that usually deals with it (null when there is none): `noInstrument` (a track has notes and nothing in its first slot), `mutedTrack` (a muted track holds clips), `emptyTracks` (tracks without clips beside tracks with them), `sameSound` (three or more tracks with notes still play the instrument every new track starts with; `tracks` names them and `tracks.instrumentsByName` gives each one that fits its name), `noKey` and `noChords` (a clock's pitched parts play and it has no key, or no chord, written), `outOfKey` (a pitched track spends a fifth or more of its notes' time outside the clock's key; `percent` says how much; not reported on clocks with key changes), `noBass` and `lowClash` (on a clock with three or more pitched parts, none of them plays mostly below C3, or two or more do; `tracks` names the ones that crowd the low end and `clips.foldNotes` moves one up), `noTune` (a clock with chords and three or more pitched parts has no part above the bass that moves one note at a time, and no audio clip that might be the singer; `clips.fromChords` with the part `melody` sketches one), `flatDynamics` (a track's sixteen or more notes, outside clips written as a pattern, all have one velocity; `clips.humanize` or `clips.setVelocities` gives them life), `noSections` (eight bars or more and no marker; `markers.fromClips` finds the sections where the tracks change and `markers.writeForm` writes them from text), `emptySection` (nothing plays in a section that is not the last) and `sameThroughout` (three or more sections with the same two or more tracks playing in each), which `markers.arrangeByName` deals with when a section is called Intro, Verse, Bridge, Outro or the like, and `markers.breakDown` section by section otherwise. `noFills` names a drum `track` that plays straight into two or more sections with no fill before any of them (no short clip ending on a marker, no beat with a fill written in); `markers.fillBefore` writes them. `abruptEnd` says a song of eight bars or more stops with two or more tracks playing to the last moment and nothing closing it (no clip named Ending, no fade to silence, no tempo change); `clips.addEnding` writes a held last chord, `markers.fadeOutEnding` a repeat that fades and `clocks.slowEnding` slows into the end. `abruptStart` says a song of sixteen bars or more with two or more sections opens with every part it has, three or more, and its first section is not called an intro; `markers.addIntro` puts the opening bars before it with the drums and the bass resting. `sameVerses` names the `marker` of a later section called Verse whose pitched parts play note for note what the first Verse plays; `markers.varyByName` turns its chords and sets the verses and the last chorus apart. `sameChords` names the `marker` of the first section called Chorus (or Refrain, or Hook) when it has, bar for bar, the chords of the first Verse and those chords move; `markers.setChords` gives that section a progression of its own and moves its parts onto it. `noBridge` says a song in a key has two or more sections called Verse and two or more called Chorus (or Refrain, or Hook) and none called a bridge, middle, break, solo, interlude or instrumental; it names the `marker` of the last chorus, and `markers.addBridge` puts a bridge before it. `evenSections` says three or more sections play equally hard although their names tell a verse or an intro from a chorus; `markers.dynamicsByName` sets them by name. `evenFaders` and `allCentre` say the mix has not been started: four or more tracks have clips and every fader is at one level, or every pan is in the middle; `tracks.roughLevels` and `tracks.spreadPans` give a first balance and a first stereo picture. `mixOver` says the mix went over full scale the last time it played: the mix meter's highest true peak since its reset (`peak`, dBTP, as `mixer.loudness` reports it) is above 0, so an export would clip; `tracks.levelByListening` sets the faders with room at the top, and `mixer.resetMeters` or a new project clears the reading. It is the one finding that depends on the song having been played. `beatOffMeter` names a drum `track` and the first `clip` on it that plays a stock beat counted another way than its bar (a beat in four in a bar of 6/8 or 3/4, the Waltz in a bar of four), which happens when a clock's meter is changed under a song; `clips.setPattern` writes a beat that fits (Waltz for 3/4, Five four for 5/4, Six eight for 6/8, Seven eight for 7/8, Slow blues for 12/8). `text` is the findings as a list, or \"Nothing stands out.\". They are things to look at, not errors: a blues is out of its key on purpose. Read-only; it never changes anything. See `project.describe` for what the project holds.",
    "params": [],
    "example": {
      "name": "Notes on a clock without key or chords",
      "argv": [
        "project",
        "review"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "finish",
    "method": "project.finish",
    "summary": "Give a sketched song its finishing touches in one step.",
    "description": "Does what `project.review` would send a script to do, for the findings that have one plain answer, as a single undo step (\"Finishing touches\"). In this order, and each only when it is still to do: three or more parts that still play the instrument a new track starts with (`sameSound`) get instruments by their tracks' names (`tracks.instrumentsByName`, step `sounds`); when three or more tracks have clips and no track has an effect yet, the tracks whose names ask for one get a first effect chain (`tracks.effectsByName`, step `effects`); the verses and the last chorus are set apart (`markers.varyByName`); when the drums play straight into every section (`noFills`) a fill is written before each section and a crash where the drums start one (`markers.fillBefore`, `markers.crash`); a song that just stops (`abruptEnd`) gets a held last chord of two bars (`clips.addEnding`); the sections are levelled by their names (`markers.dynamicsByName`); and a mix nobody has started gets a first stereo picture and a first balance (`allCentre`: `tracks.spreadPans`; `evenFaders`: `tracks.roughLevels`). `steps` lists what was done, each with the method it stands for and a `count` (changes, clips, notes or tracks, as that method counts them); it is empty, and no undo step is taken, when there was nothing to do, so a second call changes nothing. `findings` and `text` are the review afterwards: what is left is for a person to decide (a tune to write, an empty track, notes that are all hit equally hard). It goes by names, notes and settings, not by listening. With `listen` the last step, the levels, is done by ear when it is needed: the other steps are made first, then `tracks.levelByListening` starts and `listening` is true; its faders arrive when the render ends, as an undo step of their own (\"Levels by listening\"), so `findings` may still name `evenFaders` until then. Without it, or while an export or another listen runs, the levels are the rough ones by name.",
    "params": [
      {
        "name": "listen",
        "flag": "listen",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Set the levels by ear instead of by name: `tracks.levelByListening` starts when the other steps are in. Default false."
      }
    ],
    "example": {
      "name": "A song sketched from a chart gets fills, an ending, levels and a first mix",
      "argv": [
        "project",
        "finish"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "from-chart",
    "method": "project.fromChart",
    "summary": "Sketch a whole song from a chord chart, on the tracks that are there.",
    "description": "One call from a chart to something to listen to, as a single undo step (\"Song from a chart\"). The chart is written from the start of the clock with a marker for each section it names (`clocks.writeChart`: rows of chords, four bars to a line or with bar lines, and lines such as `Verse:` between them); every track gets a part from the chords, picked by the track's name, the drum track a beat (`clips.partsFromChords`); the parts sit out by section name, so the intro and the verses are thinner than the choruses (`markers.arrangeByName`); and the song gets its finishing touches (`project.finish`). `markers` are the sections, `parts` says which part each track got, `steps` what the finishing touches did, and `findings` and `text` are the review of the result: what is left is for a person, as a rule the tune. A first line such as `A Minor, 90 BPM, 3/4` (what `clocks.chordChart` writes at the top) sets the clock's key, tempo and meter as part of the same step, each only when the line gives it; without one, set the tempo and the key first (`clocks.setKey`; a chart written in Roman numerals needs a key). It is for a project whose tracks are still empty, such as a template just opened: refused when a track on the clock already has a clip, when no track there holds MIDI, or when the chart cannot be read. With `listen` the last step, the levels, is done by ear when it is needed: the other steps are made first, then `tracks.levelByListening` starts and `listening` is true; its faders arrive when the render ends, as an undo step of their own (\"Levels by listening\"), so `findings` may still name `evenFaders` until then. Without it, or while an export or another listen runs, the levels are the rough ones by name. With `band` an empty project needs no tracks of its own: when fewer than three tracks on the clock hold MIDI, Drums, Bass, Piano, Strings and Lead are added first (see the parameter) and `added` names them; undoing the song takes them away again. A chart whose first line gives no key, on a clock that has none, gets the key its chords point to (`clocks.keyFromChords`) before the parts are written.",
    "params": [
      {
        "name": "text",
        "flag": "text",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The chart, a row or a section name per line. A first line with the key, the tempo in BPM and the meter is honoured."
      },
      {
        "name": "clock",
        "flag": "clock",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The clock whose chords to write. Default: the first clock."
      },
      {
        "name": "listen",
        "flag": "listen",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Set the levels by ear instead of by name: `tracks.levelByListening` starts when the other steps are in. Default false."
      },
      {
        "name": "band",
        "flag": "band",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Bring the players too: when fewer than three tracks on the clock hold MIDI clips, tracks named Drums, Bass, Piano, Strings and Lead are added (those no track is named for already) and given instruments by name (`tracks.instrumentsByName`) and, where a name asks for one, a first effect chain (`tracks.effectsByName`; `effects` lists them), all inside the same undo step. With three or more such tracks nothing is added. Default false."
      },
      {
        "name": "style",
        "flag": "style",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "rock",
          "ballad",
          "disco",
          "reggae",
          "bossa",
          "swing",
          "house",
          "hiphop",
          "shuffle",
          "motown",
          "funk",
          "reggaeton",
          "trap",
          "waltz",
          "sixeight",
          "twelveeight",
          "fivefour",
          "seveneight"
        ],
        "description": "The feel of the sketch: the beat, what the chord player does and how the bass moves (`clips.partsFromChords` takes the same). Left out, it is the style the chart's meter asks for: `waltz` when its first line says 3/4, `sixeight` for 6/8, `twelveeight` for 12/8, `fivefour` for 5/4, `seveneight` for 7/8, and `rock` for any other meter or none (the result's `style` says which). `rock` is a backbeat, held chords and a bass on roots and fifths; `ballad` a half-time beat, held chords and held roots (`bass`); `disco` the disco beat, chords on the offbeats (`offbeat`) and a bass in octaves (`bassOctaves`); `reggae` a one drop, offbeat chords and held roots; `bossa` a bossa nova beat, a chord on every beat (`stabs`) and roots and fifths; `swing` the ride swing beat, a chord on every beat and a walking bass (`bassWalk`). Four more pair a beat that was already there with parts that suit it: `house` (four on the floor, offbeat chords, a bass in octaves), `hiphop` (boom bap, held chords, held roots), `shuffle` (the shuffle beat, a chord on every beat, a walking bass) and `motown` (the Motown beat, a chord on every beat, roots and fifths). Three more: `funk` (a Funk beat with sixteenth hats, a chord on every beat, a bass in octaves), `reggaeton` (the Dembow beat, offbeat chords, held roots) and `trap` (the Trap beat, held chords, held roots). `waltz` is the one style in three (the Waltz beat, the chord on beats two and three, the root on one): a chart whose first line names no meter is read in 3/4, which the clock is set to. `sixeight` is the same for 6/8: the Six eight beat, the chord rolled in eighths and the root on one; `twelveeight` (the Slow blues beat) is the same for 12/8, `fivefour` (the Five four beat, chords short on every beat) for 5/4 and `seveneight` (the Seven eight beat, the chord rolled in eighths) for 7/8. With `swing` and `shuffle` the pitched tracks also get swung eighths (`project.swing`, a third of the way), since those beats already play them that way."
      }
    ],
    "example": {
      "name": "The band template plays a song of six sections",
      "argv": [
        "project",
        "from-chart",
        "Intro:\nG | C\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nOutro:\nC | G"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "stock-chart",
    "method": "project.stockChart",
    "summary": "A chord chart to start a song from, in a style and a key.",
    "description": "For the blank page: a chart with a progression the style is known for, ready to hand to `project.fromChart` (with the same `style`, and `band: true` on a new project) or `clocks.writeChart`. The first line gives the key, a tempo that suits the style and the meter (4/4, 3/4 for `waltz`, 6/8 for `sixeight`, 12/8 for `twelveeight`, 5/4 for `fivefour`, 7/8 for `seveneight`); then come Intro (four bars), Verse, Chorus, Verse, Chorus (eight bars each) and a two-bar Outro on the home chord. With `bridge` an eight-bar Bridge (vi IV ii V, or VI VII iv V in a minor key) and a third Chorus come before the Outro, as the app's Sketch a song from scratch has it; the twelve-bar blues styles have no bridge. `rock` is I V vi IV with a chorus on IV I V V, `ballad` I vi IV V, `reggae` I IV I V, `bossa` and `swing` turn through seventh chords (I vi7 ii7 V7), `motown` is I vi IV V, `shuffle` is a twelve-bar blues on seventh chords (so its verses and choruses are twelve bars), and `disco`, `house`, `hiphop`, `funk`, `reggaeton` and `trap` are in a minor key. `waltz` is I vi IV V in 3/4. `sixeight` is I iii IV V in 6/8. `twelveeight` is a slow twelve-bar blues in 12/8. `fivefour` is a minor vamp in 5/4 (i v7 i v7). `seveneight` is I IV V IV in 7/8. Each style has three progressions: `variation` 0 (the default) is the one named here, 1 and 2 are others in the same key, tempo and meter, and a number past the last starts over. Nothing in the project changes: the call only returns text, to use as it is or to edit first. The app has this on the timeline's menu of a project without clips as Sketch a song from scratch, which writes the chart in the key the clock has (or the style's own) and sketches the song from it; asking for the same feel again (after an undo) brings the style's next progression.",
    "params": [
      {
        "name": "style",
        "flag": "style",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "rock",
          "ballad",
          "disco",
          "reggae",
          "bossa",
          "swing",
          "house",
          "hiphop",
          "shuffle",
          "motown",
          "funk",
          "reggaeton",
          "trap",
          "waltz",
          "sixeight",
          "twelveeight",
          "fivefour",
          "seveneight"
        ],
        "description": "The style whose progression and tempo to use. Default `rock`."
      },
      {
        "name": "root",
        "flag": "root",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "The key's first note, 0 (C) to 11 (B). Left out: C for a style in a major key, A for one in a minor key."
      },
      {
        "name": "variation",
        "flag": "variation",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "Which of the style's progressions, counted from 0. Past the last (`variations` in the result) it wraps."
      },
      {
        "name": "bridge",
        "flag": "bridge",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Add a Bridge and a third Chorus before the Outro; a twelve-bar blues (shuffle, twelveeight) gets a Solo over the verse's bars in the bridge's place. Default false."
      }
    ],
    "example": {
      "name": "A bossa nova in D",
      "argv": [
        "project",
        "stock-chart",
        "--style",
        "bossa",
        "--root",
        "2"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "styles",
    "method": "project.styles",
    "summary": "The song styles, with what each one plays.",
    "description": "Lists the styles that `project.fromChart`, `clips.partsFromChords`, `project.restyle`, `project.stockChart` and `markers.addBridge` take, in the order of the app's menus. Each row names the stock drum beat the style plays (`beat`), the part the chord player gets (`chords`) and the bass (`bass`), whether its eighths swing, how many beats its bar has (`beats`: 3 only fits a clock in 3/4, 5 only 5/4, 6 only 6/8, 7 only 7/8, 12 only 12/8, and 4 fits any other bar), and what the style's stock chart starts with: the tempo (`bpm`), the meter and whether it is in a minor key, with the number of progressions `project.stockChart` has for it (`charts`). Nothing in the project is read or changed.",
    "params": [],
    "example": {
      "name": "The styles",
      "argv": [
        "project",
        "styles"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "restyle",
    "method": "project.restyle",
    "summary": "Play a song that already exists in another style: the beat, the chords and the bass are written again where they stand.",
    "description": "A song sketched as a rock song can be heard as a swing tune or a bossa nova without starting over. On the clock's tracks, every drum clip named for a stock beat a style uses (Backbeat, Half-time, Disco, One drop, Bossa nova, Ride swing, Four on the floor, Boom bap, Shuffle, Motown, Funk, Dembow, Trap and the beats of the styles in three, 6/8 and 12/8) gets the new style's beat, every clip named Chords gets the style's chord part and every clip named Bass line its bass, each from the chords under it and in its own place, so the sections, the rests and the clips' lengths stay as they are. A drum clip that was thinned to its kick and snare, or had its hats moved to the ride, is thinned or moved the same way again. Everything else is left: the tune, a strum, an arpeggio, fills, crashes, and pitched clips that are looped, linked or written as a pattern. Notes changed by hand in a clip named Chords or Bass line are replaced, and so are their dynamics (`markers.dynamicsByName` puts those back). Going to `swing` or `shuffle` gives the clock's pitched MIDI tracks that play straight swung eighths, a third of the way; leaving them for a straight style straightens the tracks swung that way (those tracks then send `track.changed` as well). With `tempo` the clock also takes the tempo the style's stock chart has (72 for a ballad, 140 for a trap beat; `project.styles` lists them), when the clock keeps one tempo of its own: a clock with tempo changes, a link or an outside sync keeps its tempo. The result then has `bpm`, the clock's tempo after the call, and `clocks.changed` is sent when it moved. One undo step (\"Song style\"), the tempo with it. `was` is the style the drums played before (null when no drum clip was named for a style's beat). Refused when the clock has no chords, when the style's meter is not the song's (`waltz` is for 3/4, `sixeight` for 6/8, `twelveeight` for 12/8, `fivefour` for 5/4, `seveneight` for 7/8, the rest for any other meter), when the song already plays in that style, or when it has nothing a style decides. The app has this on the timeline's menu as Play the song as.",
    "params": [
      {
        "name": "style",
        "flag": "style",
        "required": true,
        "positional": true,
        "type": "string",
        "enum": [
          "rock",
          "ballad",
          "disco",
          "reggae",
          "bossa",
          "swing",
          "house",
          "hiphop",
          "shuffle",
          "motown",
          "funk",
          "reggaeton",
          "trap",
          "waltz",
          "sixeight",
          "twelveeight",
          "fivefour",
          "seveneight"
        ],
        "description": "The style to play the song in, as on `clips.partsFromChords`."
      },
      {
        "name": "clock",
        "flag": "clock",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The clock whose song to change. Default: the first clock."
      },
      {
        "name": "tempo",
        "flag": "tempo",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Also set the clock to the tempo of the style's stock chart. Default false."
      }
    ],
    "example": {
      "name": "The same song as a disco track",
      "argv": [
        "project",
        "restyle",
        "disco"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "new",
    "method": "project.new",
    "summary": "Start a new project: empty, or from a template.",
    "description": "With no template: one clock, one audio track, one MIDI track. With `template`, a copy of that template (see project.templates); the new project is unsaved, so the template itself is never changed. Unsaved changes in the current project are lost.",
    "params": [
      {
        "name": "template",
        "flag": "template",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "A template's id from project.templates. Leave out for an empty project."
      }
    ],
    "example": {
      "name": "New project",
      "argv": [
        "project",
        "new"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "templates",
    "method": "project.templates",
    "summary": "List the project templates.",
    "description": "The built-in templates first, then the person's own by name. A person's template with a built-in's id stands in for it.",
    "params": [],
    "example": {
      "name": "The built-in templates",
      "argv": [
        "project",
        "templates"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "save-template",
    "method": "project.saveTemplate",
    "summary": "Save the open project as a template.",
    "description": "Writes a copy of the project, audio included, into the templates folder (~/.signalbox/templates). The open project stays the project it was: its folder and its unsaved state do not change. Only from programs on this computer.",
    "localOnly": true,
    "params": [
      {
        "name": "name",
        "flag": "name",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The template's name. Letters, digits, spaces, - and _ are kept; anything else becomes _."
      },
      {
        "name": "replace",
        "flag": "replace",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Overwrite a template of the same name."
      }
    ],
    "example": {
      "name": "Keep this setup",
      "argv": [
        "project",
        "save-template",
        "My band"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "save",
    "method": "project.save",
    "summary": "Save the project to a folder on this computer.",
    "description": "Only from programs on this computer.",
    "localOnly": true,
    "params": [
      {
        "name": "folder",
        "flag": "folder",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The project folder; created if needed. Holds project.json and an audio folder."
      }
    ],
    "example": {
      "name": "Save to a folder",
      "argv": [
        "project",
        "save",
        "{tmp}/my-song"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "open",
    "method": "project.open",
    "summary": "Open a project folder, a project.json or a scene file from this computer.",
    "description": "Only from programs on this computer. Unsaved changes in the current project are lost.",
    "localOnly": true,
    "params": [
      {
        "name": "path",
        "flag": "path",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The folder or file."
      }
    ],
    "example": {
      "name": "Open a saved project",
      "argv": [
        "project",
        "open",
        "{tmp}/my-song"
      ]
    }
  },
  {
    "namespace": "theme",
    "verb": "list",
    "method": "theme.list",
    "summary": "List the themes there are and which one is in use.",
    "description": "Built-in themes first, then the user's themes folder (~/.signalbox/themes), then themes that extensions ship.",
    "params": [],
    "example": {
      "name": "The built-in themes",
      "argv": [
        "theme",
        "list"
      ]
    }
  },
  {
    "namespace": "theme",
    "verb": "get",
    "method": "theme.get",
    "summary": "Get a theme with every token filled in (the one in use when no id is given).",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The theme; default the one in use."
      }
    ],
    "example": {
      "name": "The light theme's accent colour",
      "argv": [
        "theme",
        "get",
        "--id",
        "light"
      ]
    }
  },
  {
    "namespace": "theme",
    "verb": "set",
    "method": "theme.set",
    "summary": "Switch to a theme. The app redraws at once and remembers the choice.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The theme."
      }
    ],
    "example": {
      "name": "Switch to the light theme",
      "argv": [
        "theme",
        "set",
        "light"
      ]
    }
  },
  {
    "namespace": "theme",
    "verb": "save",
    "method": "theme.save",
    "summary": "Save a theme to the user's themes folder, replacing one with the same id.",
    "description": "The theme lists only the tokens it changes; the rest come from its base. Built-in and extension themes cannot be replaced: save under another id.",
    "params": [
      {
        "name": "theme",
        "flag": "theme",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The theme, as in a theme file."
      },
      {
        "name": "activate",
        "flag": "activate",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Also switch to it."
      }
    ],
    "example": {
      "name": "A dark theme with an orange accent",
      "argv": [
        "theme",
        "save",
        "{\"id\":\"ember\",\"name\":\"Ember\",\"colors\":{\"accent\":\"#ff7a1a\",\"controlFill\":\"#ff7a1a\"}}",
        "--activate"
      ]
    }
  },
  {
    "namespace": "theme",
    "verb": "remove",
    "method": "theme.remove",
    "summary": "Remove a theme from the user's themes folder.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The theme."
      }
    ],
    "example": {
      "name": "Remove a saved theme",
      "argv": [
        "theme",
        "remove",
        "ember"
      ]
    }
  },
  {
    "namespace": "theme",
    "verb": "tokens",
    "method": "theme.tokens",
    "summary": "List every token a theme can set, with its default and what it colours or sizes.",
    "params": [],
    "example": {
      "name": "The first token",
      "argv": [
        "theme",
        "tokens"
      ]
    }
  },
  {
    "namespace": "theme",
    "verb": "check",
    "method": "theme.check",
    "summary": "Check a theme without saving it.",
    "params": [
      {
        "name": "theme",
        "flag": "theme",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The theme, as in a theme file."
      }
    ],
    "example": {
      "name": "A misspelt token",
      "argv": [
        "theme",
        "check",
        "{\"id\":\"oops\",\"colors\":{\"acent\":\"#ff0000\"}}"
      ]
    }
  },
  {
    "namespace": "layout",
    "verb": "list",
    "method": "layout.list",
    "summary": "List the window layouts there are and which one is in use.",
    "description": "Built-in layouts first, then the user's layouts folder (~/.signalbox/layouts), then layouts that extensions ship. modified is true when the layout in use has been changed since it was picked.",
    "params": [],
    "example": {
      "name": "The built-in layouts",
      "argv": [
        "layout",
        "list"
      ]
    }
  },
  {
    "namespace": "layout",
    "verb": "get",
    "method": "layout.get",
    "summary": "Get a layout with every region and track setting filled in (the one in use, with its changes, when no id is given).",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The layout; default the one in use."
      }
    ],
    "example": {
      "name": "Where the mixer starts",
      "argv": [
        "layout",
        "get",
        "--id",
        "default"
      ]
    }
  },
  {
    "namespace": "layout",
    "verb": "set",
    "method": "layout.set",
    "summary": "Switch to a layout. The window rearranges at once and remembers it.",
    "description": "Layouts don't change the project, so this works in show-safe mode too.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The layout."
      }
    ],
    "example": {
      "name": "Switch to tracks with their headers on the right",
      "argv": [
        "layout",
        "set",
        "headers-right"
      ]
    }
  },
  {
    "namespace": "layout",
    "verb": "save",
    "method": "layout.save",
    "summary": "Save a layout to the user's layouts folder, replacing one with the same id.",
    "description": "Regions and track settings a layout leaves out get their defaults. Built-in and extension layouts cannot be replaced: save under another id.",
    "params": [
      {
        "name": "layout",
        "flag": "layout",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The layout, as in a layout file."
      },
      {
        "name": "activate",
        "flag": "activate",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Also switch to it."
      }
    ],
    "example": {
      "name": "The mixer in the right rail",
      "argv": [
        "layout",
        "save",
        "{\"id\":\"mix-right\",\"name\":\"Mix on the right\",\"regions\":{\"right\":{\"open\":true,\"size\":520,\"views\":[\"mix\"],\"active\":\"mix\"}}}",
        "--activate"
      ]
    }
  },
  {
    "namespace": "layout",
    "verb": "remove",
    "method": "layout.remove",
    "summary": "Remove a layout from the user's layouts folder.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The layout."
      }
    ],
    "example": {
      "name": "Remove a saved layout",
      "argv": [
        "layout",
        "remove",
        "mine"
      ]
    }
  },
  {
    "namespace": "layout",
    "verb": "check",
    "method": "layout.check",
    "summary": "Check a layout without saving it.",
    "params": [
      {
        "name": "layout",
        "flag": "layout",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The layout, as in a layout file."
      }
    ],
    "example": {
      "name": "A header on the wrong side",
      "argv": [
        "layout",
        "check",
        "{\"id\":\"oops\",\"tracks\":{\"header\":\"top\"}}"
      ]
    }
  },
  {
    "namespace": "extensions",
    "verb": "list",
    "method": "extensions.list",
    "summary": "List installed extensions and whether each is running.",
    "params": [],
    "example": {
      "name": "List extensions",
      "argv": [
        "extensions",
        "list"
      ]
    }
  },
  {
    "namespace": "extensions",
    "verb": "install",
    "method": "extensions.install",
    "summary": "Install an extension from a folder on this computer and start it.",
    "description": "Signalbox keeps a reference to the folder (it does not copy it), checks the manifest, starts the extension in its own process with a token limited to the permissions the manifest asks for, and restarts it if it exits. Installing an id that is already installed replaces it. Only from programs on this computer.",
    "localOnly": true,
    "params": [
      {
        "name": "path",
        "flag": "path",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The extension's folder, holding signalbox-extension.json."
      }
    ],
    "example": {
      "name": "Install the step sequencer",
      "argv": [
        "extensions",
        "install",
        "{repo}/extensions/step-sequencer"
      ]
    }
  },
  {
    "namespace": "extensions",
    "verb": "uninstall",
    "method": "extensions.uninstall",
    "summary": "Stop and forget an extension. Its folder is left alone.",
    "params": [
      {
        "name": "extension",
        "flag": "extension",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The extension's id."
      }
    ],
    "example": {
      "name": "Uninstall the step sequencer",
      "argv": [
        "extensions",
        "uninstall",
        "org.signalbox.step-sequencer"
      ]
    }
  },
  {
    "namespace": "extensions",
    "verb": "set-enabled",
    "method": "extensions.setEnabled",
    "summary": "Start or stop an extension, and remember the choice.",
    "params": [
      {
        "name": "extension",
        "flag": "extension",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The extension's id."
      },
      {
        "name": "enabled",
        "flag": "enabled",
        "required": true,
        "positional": true,
        "type": "boolean",
        "description": "True to run it."
      }
    ],
    "example": {
      "name": "Disable the step sequencer",
      "argv": [
        "extensions",
        "set-enabled",
        "org.signalbox.step-sequencer",
        "false"
      ]
    }
  },
  {
    "namespace": "extensions",
    "verb": "restart",
    "method": "extensions.restart",
    "summary": "Restart an extension's process, picking up changed files.",
    "description": "Extensions are also restarted on their own when a file in their folder changes (hot reload), and when they exit unexpectedly (with a growing delay if they keep crashing).",
    "params": [
      {
        "name": "extension",
        "flag": "extension",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The extension's id."
      }
    ],
    "example": {
      "name": "Restart the step sequencer",
      "argv": [
        "extensions",
        "restart",
        "org.signalbox.step-sequencer"
      ]
    }
  },
  {
    "namespace": "extensions",
    "verb": "grant",
    "method": "extensions.grant",
    "summary": "Allow the permissions an extension has asked for since it was installed.",
    "description": "Installing an extension allows what its manifest asks for at that moment. When a later version of the manifest asks for more, the extra permissions wait in Extension.pendingPermissions and the extension keeps running with what it had; calls that need a waiting permission fail with 1009. This allows them (all that wait, or only the ones listed) and restarts the extension. A permission the manifest stops asking for is forgotten, so asking again later waits again. It is a person's decision: a call from an extension is refused with 1009, whatever permissions it has. Only from this computer.",
    "localOnly": true,
    "params": [
      {
        "name": "extension",
        "flag": "extension",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The extension's id."
      },
      {
        "name": "permissions",
        "flag": "permissions",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Which waiting permissions to allow. Left out: all of them."
      }
    ],
    "example": {
      "name": "Nothing waiting: the extension is returned as it is",
      "argv": [
        "extensions",
        "grant",
        "org.signalbox.step-sequencer"
      ]
    }
  },
  {
    "namespace": "extensions",
    "verb": "logs",
    "method": "extensions.logs",
    "summary": "Read the last lines an extension printed, and Signalbox's notes about it.",
    "description": "Signalbox keeps the last 500 lines for each installed extension (stdout, stderr and host notes such as started, reloaded or exited), oldest first, so you can see why an extension failed without having been subscribed to extensions.log at the time. The lines are kept in memory only and start empty when Signalbox starts.",
    "params": [
      {
        "name": "extension",
        "flag": "extension",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The extension's id."
      },
      {
        "name": "lines",
        "flag": "lines",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How many of the most recent lines to return (default 100)."
      }
    ],
    "example": {
      "name": "Why did the step sequencer stop?",
      "argv": [
        "extensions",
        "logs",
        "org.signalbox.step-sequencer",
        "--lines",
        "20"
      ]
    }
  },
  {
    "namespace": "sync",
    "verb": "get",
    "method": "sync.get",
    "summary": "Which clocks send MIDI clock, follow MIDI clock and follow Ableton Link, and whether MIDI timecode is sent.",
    "params": [],
    "example": {
      "name": "Read the sync settings",
      "argv": [
        "sync",
        "get"
      ]
    }
  },
  {
    "namespace": "sync",
    "verb": "set",
    "method": "sync.set",
    "summary": "Choose which clocks send MIDI clock, follow MIDI clock and follow Ableton Link, and set MIDI timecode out. Leave a field out to keep it.",
    "params": [
      {
        "name": "midiClockOut",
        "flag": "midi-clock-out",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Clock to send as MIDI clock."
      },
      {
        "name": "midiClockIn",
        "flag": "midi-clock-in",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Clock to follow incoming MIDI clock."
      },
      {
        "name": "link",
        "flag": "link",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Clock to follow Ableton Link."
      },
      {
        "name": "timecodeFps",
        "flag": "timecode-fps",
        "required": false,
        "positional": false,
        "type": "integer",
        "enum": [
          0,
          24,
          25,
          30
        ],
        "description": "Send MIDI timecode for the timeline at this many frames a second; 0 turns it off."
      },
      {
        "name": "timecodeOffsetSeconds",
        "flag": "timecode-offset-seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The time of day at the start of the timeline, in seconds (3600 for 01:00:00:00)."
      },
      {
        "name": "timecodeIn",
        "flag": "timecode-in",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Follow incoming MIDI timecode with the transport."
      },
      {
        "name": "ltcInput",
        "flag": "ltc-input",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "Follow timecode arriving as audio (LTC) on this hardware input, 1 for the first; 0 turns it off."
      }
    ],
    "example": {
      "name": "Send clock A as MIDI clock",
      "argv": [
        "sync",
        "set",
        "--midi-clock-out",
        "a"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "trim",
    "method": "clips.trim",
    "summary": "Trim a clip to a new start and end.",
    "description": "Positions are quarters on the track's clock. The sound stays where it was in time: trimming the front cuts it away instead of sliding it. A start moved earlier stops at the end of the clip before it on the lane. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "start",
        "flag": "start",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "The new start, in quarters on the track's clock."
      },
      {
        "name": "end",
        "flag": "end",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "The new end, in quarters on the track's clock."
      }
    ],
    "example": {
      "name": "Keep the middle of a MIDI clip",
      "argv": [
        "clips",
        "trim",
        "bells",
        "c1",
        "1",
        "3"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "split",
    "method": "clips.split",
    "summary": "Split a clip in two.",
    "description": "The left piece keeps the clip's id. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "at",
        "flag": "at",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where to cut, in quarters on the track's clock. Must be inside the clip."
      }
    ],
    "example": {
      "name": "Cut a four-quarter clip in the middle",
      "argv": [
        "clips",
        "split",
        "bells",
        "c1",
        "2"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "arrange",
    "method": "clips.arrange",
    "summary": "Put clips of one track in a new order.",
    "description": "The clips play in the order they are named, across the stretch they occupy now: the first starts where the earliest of them starts, each follows the one before, and the gaps between them stay where they were. Use it after `clips.slice` to rearrange a part bar by bar. The clips must be on one lane with no other clip of that lane among them. Automation does not move. One undo step; nothing is recorded when they are already in that order.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clips",
        "flag": "clips",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The clips, in the order they should play."
      }
    ],
    "example": {
      "name": "Swap two clips",
      "argv": [
        "clips",
        "arrange",
        "bells",
        "[\"c2\",\"c1\"]"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "split-at",
    "method": "clips.splitAt",
    "summary": "Split clips at moments in time, across tracks.",
    "description": "Cuts each clip at each time (seconds from the start of the timeline) that falls inside it, so clips on tracks with different clocks are cut at the same moment. Name the clips, or tracks to cut every clip on them. The left piece of each cut keeps the clip's id. One undo step.",
    "params": [
      {
        "name": "at",
        "flag": "at",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "Where to cut, in seconds from the start of the timeline. Times outside a clip leave it alone."
      },
      {
        "name": "clips",
        "flag": "clips",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "The clips to cut."
      },
      {
        "name": "tracks",
        "flag": "tracks",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Cut every clip on these tracks."
      }
    ],
    "example": {
      "name": "Cut a track's clips at one second",
      "argv": [
        "clips",
        "split-at",
        "[1]",
        "--tracks",
        "[\"bells\"]"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "crop",
    "method": "clips.crop",
    "summary": "Crop clips to a stretch of time, across tracks.",
    "description": "Trims each clip to the part of it between two times (seconds from the start of the timeline), so clips on tracks with different clocks are cropped to the same stretch. What is left stays where it was. A clip wholly outside the stretch, or wholly inside it, is left alone. Name the clips, or tracks to crop every clip on them. One undo step.",
    "params": [
      {
        "name": "from",
        "flag": "from",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where the stretch starts, in seconds from the start of the timeline."
      },
      {
        "name": "to",
        "flag": "to",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where it ends, in seconds. After `from`."
      },
      {
        "name": "clips",
        "flag": "clips",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "The clips to crop."
      },
      {
        "name": "tracks",
        "flag": "tracks",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Crop every clip on these tracks."
      }
    ],
    "example": {
      "name": "Keep the second beat of a one-bar clip",
      "argv": [
        "clips",
        "crop",
        "0.5",
        "1",
        "--tracks",
        "[\"drums\"]"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "clear",
    "method": "clips.clear",
    "summary": "Empty a stretch of time on some tracks or on all of them, leaving a gap.",
    "description": "Clips are cut at the edges of the stretch and the pieces inside are removed. Nothing moves, so what comes after stays in time: use it to drop the drums for two bars or to make a break. It is the opposite of `clips.crop`, and unlike `project.deleteTime` it closes no gap and leaves automation, markers and chords alone. With no `tracks`, every track is cleared. One undo step; nothing is recorded when the stretch is already empty.",
    "params": [
      {
        "name": "from",
        "flag": "from",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where the stretch starts, in seconds from the start of the timeline."
      },
      {
        "name": "to",
        "flag": "to",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where it ends, in seconds. After `from`."
      },
      {
        "name": "tracks",
        "flag": "tracks",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Clear these tracks only. Default: every track."
      }
    ],
    "example": {
      "name": "Take the second beat out of a one-bar clip",
      "argv": [
        "clips",
        "clear",
        "0.5",
        "1",
        "--tracks",
        "[\"drums\"]"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "link",
    "method": "clips.link",
    "summary": "Link clips so they share their content.",
    "description": "Linked MIDI clips hold one set of notes, controller points and loop length between them: an edit to any of them, by any method, is an edit to all, on any track. Each keeps its own place, length, offset, name and mute. Audio clips that play the same file link too: they share their gain and gain envelope, and each keeps its own trim, fades, speed and warp markers. A link holds MIDI clips or audio clips, not both. The first clip listed gives its content to the others. If one of the clips is already linked, the rest join its link. Copies and split pieces of a linked clip stay linked; an audio clip that is reversed leaves its link. Linked clips carry the same `link` id in `state.get`. One undo step.",
    "params": [
      {
        "name": "clips",
        "flag": "clips",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "Two or more MIDI clips, or two or more audio clips of one file. The first one's content becomes everyone's."
      }
    ],
    "example": {
      "name": "Make the second clip a linked copy of the first",
      "argv": [
        "clips",
        "link",
        "[{\"track\":\"bells\",\"clip\":\"c1\"},{\"track\":\"bells\",\"clip\":\"c2\"}]"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "unlink",
    "method": "clips.unlink",
    "summary": "Unlink clips so each keeps its own content.",
    "description": "Each listed clip leaves its link with the notes (or, for an audio clip, the gain and envelope) it has now and is edited on its own from here on. When that leaves one clip in a link, it is unlinked too. Clips that are not linked are left alone. One undo step.",
    "params": [
      {
        "name": "clips",
        "flag": "clips",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The clips to unlink."
      }
    ],
    "example": {
      "name": "A clip that is not linked is left alone",
      "argv": [
        "clips",
        "unlink",
        "[{\"track\":\"bells\",\"clip\":\"c1\"}]"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "capture",
    "method": "clips.capture",
    "summary": "Make a clip of what was just played, without having recorded it.",
    "description": "Every MIDI track remembers what it heard while it was not recording: its MIDI input while it is monitored, and notes played with tracks.playNote. This makes a MIDI clip of the last phrase (everything since the last silence of ten seconds, locate, or start or stop of the transport) on one track, or on every track that heard something, and forgets it. Played while the transport ran, the notes land where they sounded and the clip starts on the bar line before them. Played with the transport stopped, the first note starts the clip at the bar the playhead is in and the rest follow at the clock's tempo. Controllers and each note's own expression (MPE) come along. The clip goes on a lane of its own where it would cover another. One undo step. Error 1004 when nothing was played.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The track to capture on. Left out: every track that heard something."
      }
    ],
    "example": {
      "name": "Keep the note just played",
      "argv": [
        "clips",
        "capture",
        "--track",
        "bells"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "join",
    "method": "clips.join",
    "summary": "Join clips on a track into one.",
    "description": "Makes one clip from the first start to the last end that sounds like the clips did. MIDI clips merge their notes and controllers as heard (windows, loops and cut notes applied). Audio clips are rendered, with their gain, envelopes and fades, to a new file; gaps become silence and overlaps mix. The clips must be of one type; muted takes are refused. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clips",
        "flag": "clips",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The clips to join, at least two."
      }
    ],
    "example": {
      "name": "Join two MIDI clips with a gap between them",
      "argv": [
        "clips",
        "join",
        "bells",
        "[\"c1\",\"c2\"]"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "duplicate",
    "method": "clips.duplicate",
    "summary": "Copy a clip to another place on its track.",
    "description": "Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "start",
        "flag": "start",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Where the copy starts, in quarters on the track's clock."
      }
    ],
    "example": {
      "name": "Copy a clip to quarter 8",
      "argv": [
        "clips",
        "duplicate",
        "bells",
        "c1",
        "8"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "repeat",
    "method": "clips.repeat",
    "summary": "Repeat a clip: copies one after another from its end, a number of them or up to a time.",
    "description": "Puts copies of the clip on its track, the first starting where the clip ends and each next one where the last ends, like Duplicate after done several times. With `times`, that many copies; a clip already there is pushed along, as with any clip put on top of another. With `until` or `toEnd`, as many copies as it takes to reach that time (256 at most), the last one cut short to end there; the next clip on the clip's lane is a wall, and the copies stop at it. Give at most one of `times`, `until` and `toEnd`. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "times",
        "flag": "times",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How many copies. 1 when `until` and `toEnd` are left out too."
      },
      {
        "name": "until",
        "flag": "until",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Fill up to this time, in seconds from the timeline start."
      },
      {
        "name": "toEnd",
        "flag": "to-end",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Fill up to where the last clip of the project ends."
      }
    ],
    "example": {
      "name": "Three more of a one-bar clip",
      "argv": [
        "clips",
        "repeat",
        "drums",
        "c1",
        "--times",
        "3"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "set-loop",
    "method": "clips.setLoop",
    "summary": "Loop the start of a clip's content.",
    "description": "Content [0, loop) repeats for as long as the clip lasts. MIDI clips and audio clips that follow the tempo. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "loop",
        "flag": "loop",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Loop length in quarters; 0 turns looping off."
      }
    ],
    "example": {
      "name": "Loop the first bar",
      "argv": [
        "clips",
        "set-loop",
        "bells",
        "c1",
        "1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "set-pattern",
    "method": "clips.setPattern",
    "summary": "Write a MIDI clip as a text pattern.",
    "description": "Turns a line of mini-notation, as live coders write it, into the clip's notes: `bd*2 [~ sn] hh*4`, `c4 e4 <g4 b4>`, `[c4,e4,g4] ~ c4'min7`, `bd(3,8) hh?`, `{bd sn hh}%4`. The text describes one cycle and its steps share the cycle equally. Words are drum names (bd, sn, hh, oh, cp, rim, lt, mt, ht, cr, rd, cb), note names (c4 is note 60; no octave means 4) note numbers, or steps of the clock's key (`s1 s3 s5`; `s1'` is the key's own chord on that step, `s5'7` its seventh; C major with no key). Patterns in steps are read again when the key changes. `~` is a rest, `[a b]` fits several steps into one, `a,b` plays together, `<a b>` takes turns each cycle, `a|b` takes one of them each cycle by chance (fixed when the text is read; eight cycles are written), `a*2` plays twice as fast, `a/2` half as fast, `a(3,8)` spreads 3 hits over 8 steps, `a?` plays half the time, `a^` is an accent and `a^0.4` a velocity, `a@3` lasts three steps, `a!3` repeats, `_` holds the step before. The clip's notes are replaced and it loops over as many cycles as the pattern needs to come round (at most 64). The clip keeps the text until its notes are edited another way. An empty pattern turns it back into an ordinary clip and keeps the notes. Runs when called, as an edit: nothing is evaluated while audio plays. Undoable. A pattern that cannot be read is error 1004 with `data.at`, the character it went wrong at.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "pattern",
        "flag": "pattern",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The pattern text; empty to make the clip an ordinary one again."
      },
      {
        "name": "cycle",
        "flag": "cycle",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Quarters one cycle lasts. Left out: what the clip had before, or one bar of the track's clock."
      }
    ],
    "example": {
      "name": "Kick and snare, turn about, over four quarters",
      "argv": [
        "clips",
        "set-pattern",
        "bells",
        "c1",
        "bd sn bd sn",
        "--cycle",
        "4"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "set-fades",
    "method": "clips.setFades",
    "summary": "Set an audio clip's fade-in and fade-out.",
    "description": "Equal-power fades, in seconds. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "fadeIn",
        "flag": "fade-in",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Fade-in in seconds."
      },
      {
        "name": "fadeOut",
        "flag": "fade-out",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Fade-out in seconds."
      }
    ],
    "example": {
      "name": "Fade a sample in and out",
      "argv": [
        "clips",
        "set-fades",
        "bells",
        "c1",
        "--fade-in",
        "0.01",
        "--fade-out",
        "0.5"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "crossfade",
    "method": "clips.crossfade",
    "summary": "Crossfade an audio clip into the clip that follows it.",
    "description": "For an audio clip that plays at its own speed, with another audio clip starting exactly where it ends on the same lane (the two halves of a split, for example). The clip plays `seconds` more of its source past its end while it fades out, and the next clip fades in over the same time, both equal power, so the level holds across the join. The length is shortened to the source left after the clip's end and to the next clip's length. 0 removes the crossfade. It goes away by itself when an edit parts the two clips. Clips that follow the tempo are refused for now. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The earlier clip's id."
      },
      {
        "name": "seconds",
        "flag": "seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Crossfade length in seconds. 0 removes it."
      }
    ],
    "example": {
      "name": "Smooth a cut",
      "argv": [
        "clips",
        "crossfade",
        "bells",
        "c1",
        "--seconds",
        "0.05"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "set-warp",
    "method": "clips.setWarp",
    "summary": "Set an audio clip's warp markers.",
    "description": "Replaces all of the clip's warp markers; an empty list removes them. Each marker pins a moment of the audio file to a content quarter, and the audio between two markers is stretched evenly, so a late hit can be pulled onto the beat without cutting the clip. Before the first marker and after the last the clip runs at its source tempo. A clip playing at its own speed starts following the tempo (sounding the same at today's tempo). Refused when two markers cross, lie outside the file, or stretch the audio by more than 8 times. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "markers",
        "flag": "markers",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The markers, in any order."
      }
    ],
    "example": {
      "name": "Play the first half second over a whole quarter",
      "argv": [
        "clips",
        "set-warp",
        "bells",
        "c1",
        "[{\"quarter\":0,\"time\":0},{\"quarter\":1,\"time\":0.25}]"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "warp-to-grid",
    "method": "clips.warpToGrid",
    "summary": "Quantize audio: pull the hits of an audio clip onto the grid.",
    "description": "Finds where sounds start in the clip (as clips.transients does), puts a warp marker on each, and moves each toward the nearest grid line of the timeline. The clip's ends stay where they are. Replaces the clip's warp markers; a clip at its own speed starts following the tempo. Hits that would need an extreme stretch are left alone. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "grid",
        "flag": "grid",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Quarters between grid lines (0.25 = sixteenths)."
      },
      {
        "name": "strength",
        "flag": "strength",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "How far each hit moves toward its line, 0 to 1."
      },
      {
        "name": "sensitivity",
        "flag": "sensitivity",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "0 finds only strong hits, 1 soft attacks too."
      }
    ]
  },
  {
    "namespace": "clips",
    "verb": "set-gain",
    "method": "clips.setGain",
    "summary": "Set a clip's gain.",
    "description": "Audio clips. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "gain",
        "flag": "gain",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Linear gain, 0 to 8 (1 leaves the sound as it is)."
      }
    ],
    "example": {
      "name": "Halve a sample's level",
      "argv": [
        "clips",
        "set-gain",
        "bells",
        "c1",
        "0.5"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "set-follow-tempo",
    "method": "clips.setFollowTempo",
    "summary": "Make an audio clip follow the track's tempo, or play at its own speed.",
    "description": "Following the tempo time-stretches the sound (pitch stays). The clip then has a length, offset and loop in quarters like a MIDI clip. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "on",
        "flag": "on",
        "required": true,
        "positional": true,
        "type": "boolean",
        "description": "true to follow the tempo, false for the source's own speed."
      },
      {
        "name": "bpm",
        "flag": "bpm",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The tempo the source was played at. Left out: the tempo at the clip now, so nothing changes until the tempo does."
      }
    ],
    "example": {
      "name": "A sample recorded at 100 bpm",
      "argv": [
        "clips",
        "set-follow-tempo",
        "bells",
        "c1",
        "true",
        "--bpm",
        "100"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "rename",
    "method": "clips.rename",
    "summary": "Rename a clip.",
    "description": "Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "name",
        "flag": "name",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The new name."
      }
    ],
    "example": {
      "name": "Name a clip",
      "argv": [
        "clips",
        "rename",
        "bells",
        "c1",
        "Verse"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "set-muted",
    "method": "clips.setMuted",
    "summary": "Mute or unmute a clip.",
    "description": "A muted clip stays where it is but isn't heard, like an unused take. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "muted",
        "flag": "muted",
        "required": true,
        "positional": true,
        "type": "boolean",
        "description": "True to silence the clip."
      }
    ],
    "example": {
      "name": "Mute a clip",
      "argv": [
        "clips",
        "set-muted",
        "bells",
        "c1",
        "true"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "set-colour",
    "method": "clips.setColour",
    "summary": "Give a clip a colour of its own.",
    "description": "A clip is drawn in its track's colour until it has one of its own: one of the theme's six, 0 to 5, the ones clocks, groups and markers use. -1 takes it away. Handy for marking sections or takes. Copies and pieces split from the clip keep it. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "colour",
        "flag": "colour",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "0 to 5 for one of the theme's six colours, -1 for the track's colour again."
      }
    ],
    "example": {
      "name": "Colour a clip",
      "argv": [
        "clips",
        "set-colour",
        "bells",
        "c1",
        "2"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "set-lane",
    "method": "clips.setLane",
    "summary": "Move a clip to another lane.",
    "description": "Lanes are rows within one track, so takes can sit above each other. Muting decides what is heard. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "lane",
        "flag": "lane",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "0 for the first lane."
      }
    ],
    "example": {
      "name": "Put a clip on the second lane",
      "argv": [
        "clips",
        "set-lane",
        "bells",
        "c1",
        "1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "comp",
    "method": "clips.comp",
    "summary": "Choose which take is heard over a range (comping).",
    "description": "Makes the clip the one heard from start to end. Other clips of the same type (audio or MIDI) that overlap the range are split at its edges and their pieces inside are muted; the chosen clip is split the same way and its piece inside is unmuted. Leave out start and end for the whole clip. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "start",
        "flag": "start",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Quarters on the track's clock. Left out: the clip's start."
      },
      {
        "name": "end",
        "flag": "end",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Quarters on the track's clock. Left out: the clip's end."
      }
    ],
    "example": {
      "name": "Use the second take for quarters 1 to 3",
      "argv": [
        "clips",
        "comp",
        "bells",
        "c2",
        "--start",
        "1",
        "--end",
        "3"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "set-envelope",
    "method": "clips.setEnvelope",
    "summary": "Replace an audio clip's gain envelope.",
    "description": "Points are placed by source time, so the shape stays on the sound when the clip is trimmed, split or stretched. An empty list makes the clip flat again. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "envelope",
        "flag": "envelope",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The new points, in any order."
      }
    ],
    "example": {
      "name": "Duck the tail of a sample",
      "argv": [
        "clips",
        "set-envelope",
        "bells",
        "c1",
        "[{\"at\":0.5,\"gain\":1},{\"at\":0,\"gain\":1},{\"at\":1,\"gain\":0.25}]"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "reverse",
    "method": "clips.reverse",
    "summary": "Play an audio clip backwards.",
    "description": "Writes a reversed copy of the source next to the project's audio and points the clip at it; the same stretch of sound plays in the same place, back to front. The envelope is mirrored with it. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      }
    ],
    "example": {
      "name": "Reverse a sample",
      "argv": [
        "clips",
        "reverse",
        "bells",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "normalize",
    "method": "clips.normalize",
    "summary": "Set an audio clip's gain so its loudest moment reaches a level.",
    "description": "Measures the loudest sample the clip plays (after its envelope) and sets the clip gain. The audio file is not changed. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "peak",
        "flag": "peak",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "The level to reach, in dBFS."
      }
    ],
    "example": {
      "name": "Normalize to -1 dBFS",
      "argv": [
        "clips",
        "normalize",
        "bells",
        "c1",
        "--peak",
        "-1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "transients",
    "method": "clips.transients",
    "summary": "Find where sounds start inside an audio clip.",
    "description": "Drum hits, plucks and note attacks, as quarters on the track's clock, at least 50 ms apart. Nothing within 10 ms of the clip start is listed. Nothing changes; use clips.slice to cut there.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "sensitivity",
        "flag": "sensitivity",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "0 finds only strong hits, 1 soft attacks too."
      }
    ],
    "example": {
      "name": "A single bell has no cut points after its start",
      "argv": [
        "clips",
        "transients",
        "bells",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "to-midi",
    "method": "clips.toMidi",
    "summary": "Write the notes heard in an audio clip as a MIDI clip.",
    "description": "Listens to an audio clip and adds a MIDI clip with what it hears, at the same place and of the same length. Mode melody follows one note at a time (a voice, a bass, a lead; about 40 Hz to 1500 Hz; chords are not understood). Mode expressive is melody that also gives each note the pitch movement heard inside it (vibrato, a scoop, drift) as the note's own bend, as an MPE controller would have played it, and joins two notes connected by a slide into one bent note. Mode drums turns each hit into a kick (note 36), snare (38) or closed hi-hat (42) by where its energy sits, an open hi-hat (46) or crash cymbal (49) when a bright hit rings on, or a low, mid or high tom (45, 47, 50) when it rings at a clear pitch. The notes go on toTrack, or on a new track when it is left out: a MIDI track for a melody (expressive too), a trigger track with the Drum Machine for drums. The audio clip stays as it is. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "mode",
        "flag": "mode",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "melody",
          "expressive",
          "drums"
        ],
        "description": "melody (one note at a time), expressive (melody with each note's pitch movement as its own bend) or drums."
      },
      {
        "name": "toTrack",
        "flag": "to-track",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "A track that holds notes, to put the clip on. Left out: a new track."
      },
      {
        "name": "sensitivity",
        "flag": "sensitivity",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "0 keeps only clear, loud notes and strong hits; 1 takes quiet ones too."
      }
    ],
    "example": {
      "name": "Turn a bell sample into its note on a new track",
      "argv": [
        "clips",
        "to-midi",
        "bells",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "to-tracks-by-pitch",
    "method": "clips.toTracksByPitch",
    "summary": "Put each pitch of a MIDI clip on a track of its own.",
    "description": "For every pitch in the clip a copy of the clip's track is made right below it, with its sounds, settings and mix strip and without its clips, named after the track and the note (`Drums C1`), the highest pitch on top. Each gets a clip in the same place holding that pitch's notes as they are heard (loops unrolled). The clip itself stays where it is, so mute or remove it once the new tracks play. Use it to give the kick, the snare and the hats of one drum clip their own tracks and strips. Refused when the clip's notes are all of one pitch or of more than 16. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      }
    ],
    "example": {
      "name": "A kick and a snare each get a track",
      "argv": [
        "clips",
        "to-tracks-by-pitch",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "call-and-answer",
    "method": "clips.callAndAnswer",
    "summary": "Split a part into a call and an answer on two tracks.",
    "description": "A copy of the clip's track is made right below it, with its sounds, settings and mix strip and without its clips, named after the track (`Lead answer`). The two then trade phrases of `bars` bars, counted from the clip's start: the clip keeps what it plays in the first, third and fifth phrase, and the new track gets a clip in the same place with the phrases between. Both hold the notes as they were heard (loops unrolled; a linked clip is unlinked and a clip written as a pattern becomes plain notes). Give the new track another instrument, an octave (`tracks.transpose`) or a place in the stereo field and one line becomes a conversation. Refused when `bars` is not 1, 2 or 4 or when one side would be left with no notes. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "bars",
        "flag": "bars",
        "required": false,
        "positional": false,
        "type": "integer",
        "enum": [
          1,
          2,
          4
        ],
        "description": "How long each phrase is: 1 (the default), 2 or 4 bars."
      }
    ],
    "example": {
      "name": "Two bars become a bar each",
      "argv": [
        "clips",
        "call-and-answer",
        "drums",
        "c1"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "from-looper",
    "method": "clips.fromLooper",
    "summary": "Keep a Looper's loop as an audio clip.",
    "description": "Writes what the built-in Looper in a track's slot holds to a WAV file in the project's audio folder and adds it as an audio clip: on toTrack, or on the looper's own track when that is an audio track, or else on a new audio track beside it. The clip starts at start, or at the bar line at or before the playhead, is as long as the loop and follows the tempo from the tempo it was looped at. The looper keeps its loop and goes on playing; stop or clear it yourself (its mode and clear parameters). Refused while the loop's first pass is still being recorded. One undo step. See docs/LOOPER.md.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot the Looper is in (1 and up)."
      },
      {
        "name": "toTrack",
        "flag": "to-track",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "An audio track to put the clip on. Left out: the looper's track if it is an audio track, else a new audio track."
      },
      {
        "name": "start",
        "flag": "start",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Where the clip starts, in quarters on the track's clock. Left out: the bar line at or before the playhead."
      }
    ]
  },
  {
    "namespace": "clips",
    "verb": "slice",
    "method": "clips.slice",
    "summary": "Cut a clip into pieces.",
    "description": "Splits at each position in `at` that is inside the clip. With `bars`, at each bar line inside it, following meter changes. With `every`, every so many quarters, counted from the bar line before the clip so the cuts sit on the grid (`1` is quarter notes, `0.5` eighths). With none of them, at the transients clips.transients finds. Give at most one of `at`, `bars` and `every`. The pieces come back left to right and the first keeps the clip's id. One undo step for the whole slice. Use the grid to rearrange a part bar by bar or to chop a loop into steps.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "at",
        "flag": "at",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Where to cut, in quarters on the track's clock. Positions outside the clip are skipped."
      },
      {
        "name": "bars",
        "flag": "bars",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "True to cut at every bar line inside the clip."
      },
      {
        "name": "every",
        "flag": "every",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Cut every so many quarters, on the grid."
      },
      {
        "name": "sensitivity",
        "flag": "sensitivity",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Without `at`: how readily transients are found, 0 to 1."
      }
    ],
    "example": {
      "name": "Cut a clip into quarters",
      "argv": [
        "clips",
        "slice",
        "bells",
        "c1",
        "--at",
        "[3,1,2,7]"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "peaks",
    "method": "clips.peaks",
    "summary": "Read an audio clip's waveform for drawing.",
    "description": "The lowest and highest sample of each of `points` equal pieces of the source (all channels together). Nothing changes.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "points",
        "flag": "points",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How many pieces."
      },
      {
        "name": "from",
        "flag": "from",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "First source frame. Default: the start of the source."
      },
      {
        "name": "to",
        "flag": "to",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "Source frame to stop before. Default: the end of the source."
      }
    ],
    "example": {
      "name": "Four points of a bell",
      "argv": [
        "clips",
        "peaks",
        "bells",
        "c1",
        "--points",
        "4"
      ]
    }
  },
  {
    "namespace": "ports",
    "verb": "register",
    "method": "ports.register",
    "summary": "Register an output port: this connection then receives a ports.frame event for it about rateHz times a second, ahead of time.",
    "description": "For drivers such as DMX lighting. The port goes away when this connection closes. Registering an id again from the same connection updates it.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The port's id, unique in this session."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "A display name. Default: the id."
      },
      {
        "name": "rateHz",
        "flag": "rate-hz",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Default 40."
      },
      {
        "name": "latencyMs",
        "flag": "latency-ms",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Default 0."
      },
      {
        "name": "leadMs",
        "flag": "lead-ms",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Default 120."
      },
      {
        "name": "mirror",
        "flag": "mirror",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Receive the frames of the tracks routed to this other port as well, e.g. a visualizer next to a driver."
      }
    ],
    "example": {
      "name": "Register a DMX port",
      "argv": [
        "ports",
        "register",
        "dmx",
        "--name",
        "DMX"
      ]
    }
  },
  {
    "namespace": "ports",
    "verb": "unregister",
    "method": "ports.unregister",
    "summary": "Remove an output port this connection registered.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The port's id."
      }
    ],
    "example": {
      "name": "Remove the DMX port",
      "argv": [
        "ports",
        "unregister",
        "dmx"
      ]
    }
  },
  {
    "namespace": "ports",
    "verb": "list",
    "method": "ports.list",
    "summary": "List the output ports registered now.",
    "params": [],
    "example": {
      "name": "No ports yet",
      "argv": [
        "ports",
        "list"
      ]
    }
  },
  {
    "namespace": "signals",
    "verb": "register-type",
    "method": "signals.registerType",
    "summary": "Offer a kind of signal track (its lanes, port and mixer controls) that people can add from the app or tracks.add.",
    "description": "Goes away when this connection closes; tracks already made from it stay.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The type's id; use your extension id as a prefix, e.g. org.example.dmx/light."
      },
      {
        "name": "name",
        "flag": "name",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A display name, also the base of new tracks' names."
      },
      {
        "name": "port",
        "flag": "port",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Port for new tracks."
      },
      {
        "name": "loop",
        "flag": "loop",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Loop length for new tracks in quarters; 0 for none."
      },
      {
        "name": "lanes",
        "flag": "lanes",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "Template lanes for new tracks."
      },
      {
        "name": "controls",
        "flag": "controls",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Mixer controls for tracks of this type, kept as declared."
      }
    ],
    "example": {
      "name": "Offer a one-channel light",
      "argv": [
        "signals",
        "register-type",
        "org.example/light",
        "Light",
        "[{\"id\":\"dim\",\"name\":\"Dimmer\",\"min\":0,\"max\":255,\"address\":\"1/1\"}]",
        "--port",
        "dmx"
      ]
    }
  },
  {
    "namespace": "signals",
    "verb": "list-types",
    "method": "signals.listTypes",
    "summary": "List the signal track types offered now.",
    "params": [],
    "example": {
      "name": "No types yet",
      "argv": [
        "signals",
        "list-types"
      ]
    }
  },
  {
    "namespace": "signals",
    "verb": "get",
    "method": "signals.get",
    "summary": "A signal track's lanes, loop and port.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A signal track's id."
      }
    ],
    "example": {
      "name": "Read a new signal track",
      "argv": [
        "signals",
        "get",
        "t3"
      ]
    }
  },
  {
    "namespace": "signals",
    "verb": "set",
    "method": "signals.set",
    "summary": "Change a signal track's port, loop or lanes (all lanes at once). Leave a field out to keep it. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A signal track's id."
      },
      {
        "name": "port",
        "flag": "port",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Output port id; \"\" for none."
      },
      {
        "name": "loop",
        "flag": "loop",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Repeat every this many quarters; 0 plays once."
      },
      {
        "name": "lanes",
        "flag": "lanes",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Every lane, replacing the current ones."
      }
    ],
    "example": {
      "name": "Loop a 7/8 bar on the DMX port",
      "argv": [
        "signals",
        "set",
        "t3",
        "--port",
        "dmx",
        "--loop",
        "3.5"
      ]
    }
  },
  {
    "namespace": "signals",
    "verb": "set-lane",
    "method": "signals.setLane",
    "summary": "Add or replace one lane of a signal track (matched by id). One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A signal track's id."
      },
      {
        "name": "lane",
        "flag": "lane",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The lane; an existing lane with the same id is replaced."
      }
    ],
    "example": {
      "name": "Fade up over a bar",
      "argv": [
        "signals",
        "set-lane",
        "t3",
        "{\"id\":\"value\",\"points\":[{\"quarter\":0,\"value\":0},{\"quarter\":4,\"value\":1}]}"
      ]
    }
  },
  {
    "namespace": "project",
    "verb": "preload",
    "method": "project.preload",
    "summary": "Read the next project ahead of time, while this one keeps playing, so project.open of the same path starts at once.",
    "description": "Reads the project file, its audio clips and its Faust modules and plugins (in the background; show.get says when they are ready). Only one project is preloaded at a time: preloading another replaces it, and opening a different project drops it. If the file changes before it opens, it is read again. Only from programs on this computer.",
    "localOnly": true,
    "params": [
      {
        "name": "path",
        "flag": "path",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The folder or file, as for project.open."
      }
    ],
    "example": {
      "name": "Preload the next song",
      "argv": [
        "project",
        "preload",
        "{tmp}/next-song"
      ]
    }
  },
  {
    "namespace": "show",
    "verb": "get",
    "method": "show.get",
    "summary": "Performance mode: whether show-safe is on, and the preloaded next project.",
    "params": [],
    "example": {
      "name": "Read the show state",
      "argv": [
        "show",
        "get"
      ]
    }
  },
  {
    "namespace": "show",
    "verb": "set",
    "method": "show.set",
    "summary": "Turn show-safe mode on or off.",
    "description": "While it is on, methods that change the project's structure (adding or removing tracks, clips, buses and slots, changing meters and links, installing extensions, starting an export) are refused with error 1010, from the API and in the app. Playing, stopping, tempo, mixing, muting and opening projects still work. It is not saved in the project.",
    "params": [
      {
        "name": "safe",
        "flag": "safe",
        "required": true,
        "positional": true,
        "type": "boolean",
        "description": "True to lock structural edits."
      }
    ],
    "example": {
      "name": "Lock the show",
      "argv": [
        "show",
        "set",
        "true"
      ]
    }
  },
  {
    "namespace": "bus",
    "verb": "post",
    "method": "bus.post",
    "summary": "Send a message to every client listening for bus.message: a way for an extension's panel and its process (or two extensions) to talk.",
    "description": "Messages are not stored: only connections subscribed at the time get them, the sender included. Keep them small (64 KB at most).",
    "params": [
      {
        "name": "topic",
        "flag": "topic",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "What the message is about; use your extension id, or id/something."
      },
      {
        "name": "data",
        "flag": "data",
        "required": false,
        "positional": false,
        "description": "Anything JSON."
      }
    ],
    "example": {
      "name": "Ask a setlist for its state",
      "argv": [
        "bus",
        "post",
        "org.example.demo",
        "--data",
        "{\"want\":\"state\"}"
      ]
    }
  },
  {
    "namespace": "clips",
    "verb": "set-controls",
    "method": "clips.setControls",
    "summary": "Replace a MIDI clip's controller points: CCs, pitch bend and pressure.",
    "description": "Each point sends one MIDI message when the clip plays it (at the same moment, before any note that starts there). Loops and offsets apply as for notes. Undoable.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "clip",
        "flag": "clip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The clip's id."
      },
      {
        "name": "controls",
        "flag": "controls",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The new points, in any order."
      }
    ],
    "example": {
      "name": "A mod wheel swell",
      "argv": [
        "clips",
        "set-controls",
        "bells",
        "c1",
        "[{\"start\":0,\"cc\":1,\"value\":0},{\"start\":2,\"cc\":1,\"value\":1},{\"start\":1,\"cc\":128,\"value\":0.5}]"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "list",
    "method": "markers.list",
    "summary": "List the markers, in time order.",
    "params": [],
    "example": {
      "name": "No markers yet",
      "argv": [
        "markers",
        "list"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "add",
    "method": "markers.add",
    "summary": "Add a marker at a time on the timeline.",
    "description": "Undoable. Without a name it gets the next free letter (A, B, ...). A marker is also a cue: it joins the cue list, after the cue of the marker before it in time.",
    "params": [
      {
        "name": "seconds",
        "flag": "seconds",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Seconds from the start."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Shown in the markers lane."
      },
      {
        "name": "colour",
        "flag": "colour",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Index into the theme's clock colours; null or left out for the default."
      },
      {
        "name": "end",
        "flag": "end",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Its end marker, in seconds, after the marker (its section and cue end there); left out for none."
      }
    ],
    "example": {
      "name": "Mark the chorus",
      "argv": [
        "markers",
        "add",
        "32",
        "--name",
        "Chorus"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "write-form",
    "method": "markers.writeForm",
    "summary": "Lay a song's form out as markers, written as text.",
    "description": "Takes the sections of a song with their lengths in bars, such as `Intro 4 | Verse 8 | Chorus 8 | Verse 8 | Chorus 8 | Outro 4`, and puts a marker at the start of each, counted in bars of the clock from the bar line at or after `at`, plus one named End where the last section ends. Sections are separated by `|`, commas or line breaks; a section with no number gets eight bars; `Verse x8` and `Verse: 8 bars` read the same as `Verse 8`. Sections of the same name share a colour. Markers that were inside the stretch go. The sections can then be selected, duplicated, moved and deleted by their markers (`markers.duplicateSection` and the others). One undo step.",
    "params": [
      {
        "name": "text",
        "flag": "text",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The sections, for example `Intro 4 | Verse 8 | Chorus 8`."
      },
      {
        "name": "clock",
        "flag": "clock",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The clock whose bars are counted. The first clock when left out."
      },
      {
        "name": "at",
        "flag": "at",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Seconds from the start where the form begins; it starts on the bar line at or after this. Default 0."
      },
      {
        "name": "replace",
        "flag": "replace",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "`true` also removes the markers after the end of the form, so a changed form replaces the old one whole. Default `false`: only markers inside the stretch the form covers go."
      }
    ],
    "example": {
      "name": "A short song at 120 BPM in 4/4",
      "argv": [
        "markers",
        "write-form",
        "Intro 2 | Verse 4 | Chorus 4 | Verse 4"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "from-clips",
    "method": "markers.fromClips",
    "summary": "Mark the sections of a song arranged without markers, from where the playing tracks change.",
    "description": "For a song that was built by arranging clips and never given markers. Bar by bar of the clock, the tracks with a clip that is not muted are taken, and a marker goes on each bar line where that set of tracks differs from the bar before: where the drums come in, where the lead drops out. Stretches with the same tracks playing get the same letter and colour (A, B, A, C), so a returning verse shows as one; a stretch where nothing plays gets no marker. The letters are names to replace (`markers.update`, or `markers.writeForm` with `replace`), and from there every section tool works. One undo step. Refused when the song already has markers, when it holds no clips, or when the same tracks play from start to end.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The clock whose bars are counted. The first clock when left out."
      }
    ],
    "example": {
      "name": "The bells come in at bar 3",
      "argv": [
        "markers",
        "from-clips"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "name-by-parts",
    "method": "markers.nameByParts",
    "summary": "Name sections that only have letters, from how many tracks play in each.",
    "description": "The step after `markers.fromClips`, or for markers dropped in without names: a section whose name is a single letter, `Section 3` or `Marker 2` gets a name from how full it is on the clock. The sections with the most tracks playing become `Chorus`, thinner ones `Verse`, a thinner first section `Intro`, a thinner last one `Outro`, and a section in the middle with half the tracks or fewer, after a chorus, `Breakdown`. A marker with a name somebody chose keeps it, and markers of one name share a colour. It is a first guess to correct with `markers.update`; the names then steer `markers.arrangeByName`, `markers.fillSections` and the chord chart. One undo step. Refused when there are fewer than two sections, when every section already has a name, or when as many tracks play in every section.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The clock whose bars are counted. The first clock when left out."
      }
    ],
    "example": {
      "name": "The drums alone, then everyone",
      "argv": [
        "markers",
        "name-by-parts"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "form",
    "method": "markers.form",
    "summary": "Read the song's sections back as text.",
    "description": "The markers as a form, `Intro 4 | Verse 8 | Chorus 8`: each marker's name and how many bars of the clock lie between it and the next marker (to the nearest bar, one at least). A last marker named `End` closes the form and is not a section; without one, the last section runs to the end of the last clip, and has no number when nothing follows its marker. Change the text and hand it to `markers.writeForm` with `at` to lay the song out again. Changes nothing. `text` is empty when the project has no markers.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The clock whose bars are counted. The first clock when left out."
      }
    ],
    "example": {
      "name": "Two sections and an End marker at 120 BPM in 4/4",
      "argv": [
        "markers",
        "form"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "outline",
    "method": "markers.outline",
    "summary": "Read the song as sections: where each is, its chords and which tracks play in it.",
    "description": "The whole arrangement in one read, for an agent (or a script) to take in before changing anything. Each marker starts a section that runs to the next marker, to its own end marker, or to the end of the last clip; what lies before the first marker is a section without a marker, and a song without markers is one section. Every section has its place in seconds, its first bar (counted from 1) and its length in bars of the clock, the chords sounding in it written bar by bar (`Am F | C G`, at most 64 bars; a bar without a new chord repeats the one still sounding; empty without chords) and the ids of the tracks that sound in it: those with a clip there that is not muted. `text` says the same in one line a section. Changes nothing. `style` names the feel the song is played in when its drums play one of the styles' stock beats, so a part added later (`markers.addBridge`, `clips.partsFromChords` with the same `style`) can match.",
    "params": [
      {
        "name": "clock",
        "flag": "clock",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The clock whose bars and chords to read. Default: the first clock."
      }
    ],
    "example": {
      "name": "A verse and a chorus",
      "argv": [
        "markers",
        "outline"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "update",
    "method": "markers.update",
    "summary": "Rename, move or recolour a marker.",
    "description": "Undoable. Only the fields given change. Moving a marker moves its end marker with it, unless end is given too.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "New name."
      },
      {
        "name": "seconds",
        "flag": "seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "New time, seconds from the start."
      },
      {
        "name": "colour",
        "flag": "colour",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Index into the theme's clock colours; null for the default."
      },
      {
        "name": "end",
        "flag": "end",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Its end marker, in seconds, after the marker; null removes it. Left out on update, the end moves with the marker."
      }
    ],
    "example": {
      "name": "Move a marker",
      "argv": [
        "markers",
        "update",
        "m1",
        "--seconds",
        "40"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "remove",
    "method": "markers.remove",
    "summary": "Remove a marker.",
    "description": "Undoable.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker."
      }
    ],
    "example": {
      "name": "Remove a marker",
      "argv": [
        "markers",
        "remove",
        "m1"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "duplicate-section",
    "method": "markers.duplicateSection",
    "summary": "Play a section twice: the stretch from a marker to the next one.",
    "description": "A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The section is repeated right after itself on every track, as `project.duplicateTime` does over that stretch (see it for what moves), and the copy gets a marker of its own with the section's name and colour. One undo step. Refused when nothing comes after the marker.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      }
    ],
    "example": {
      "name": "The verse twice",
      "argv": [
        "markers",
        "duplicate-section",
        "m1"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "fill-sections",
    "method": "markers.fillSections",
    "summary": "Copy a section's clips over every other section of the same name.",
    "description": "A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. Every other section whose marker has the same name is cleared and gets copies of this section's clips, each as far into its section as the original is into this one: write the verse once, then fill every Verse with it. A section shorter than this one gets as much as fits, the last clip cut at its end; a longer one is left empty after the copies. Clips that cross this section's edges are cut there first. Markers, chords, tempo and meter stay as they are, and automation is copied with the clips when automation follows clips. One undo step. Refused when the marker has no name or no other section carries it.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      }
    ],
    "example": {
      "name": "Every verse like the first",
      "argv": [
        "markers",
        "fill-sections",
        "m1"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "transpose-section",
    "method": "markers.transposeSection",
    "summary": "Move one section up or down by semitones: its notes and its chords.",
    "description": "A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The notes of the MIDI clips in it move by `semitones` on every MIDI track without a drum machine, and so do the chords over it on every clock: the last chorus a tone higher in one call. Clips that cross the section's edges are cut there, a linked clip in the section becomes its own, and the chord lane gets a chord at each edge where one is needed so the chords outside read as before. Keys and key changes stay unless `key` is true; audio clips are not changed. One undo step. Refused when the marker starts no section. With `toEnd` the move does not stop at the section's end: every clip, chord and (with `key`) key change from the marker to the end of the song moves, and nothing is put back afterwards. That is the lift into a last chorus that stays up; in the app it is From here to the end on the same menu. With `tracks` only those tracks' notes move and the chords and keys stay where they are, whatever `key` says: one part an octave higher for the last chorus. A track with a drum machine is refused there.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "semitones",
        "flag": "semitones",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "How far to move, -24 to 24, not 0."
      },
      {
        "name": "key",
        "flag": "key",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Move the key too over the section, on every clock that has one: a key change at the section's start and one back at its end (the clock's own key when the section starts the song). The app's menu does. Default false."
      },
      {
        "name": "toEnd",
        "flag": "to-end",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Move everything from the marker to the end of the song, not only its section. Default false."
      },
      {
        "name": "tracks",
        "flag": "tracks",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Move only these tracks' notes, and leave the chords and keys alone. Left out: every pitched MIDI track, and the chords."
      }
    ],
    "example": {
      "name": "The second half of a clip up a tone",
      "argv": [
        "markers",
        "transpose-section",
        "m1",
        "2"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "fade-section",
    "method": "markers.fadeSection",
    "summary": "Fade the song out, or in, over a section.",
    "description": "A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The fade is written as volume automation on everything that reaches the mix outputs directly: the groups sent there and any track sent straight there. `out` falls from the level at the section's start to silence at its end; `in` rises from silence to the level at its end. The ramp falls fast and eases, which sounds even. Volume automation outside the section reads as before, except that a fade out of the last section stays silent after it, so reverb tails do not come back. The points are ordinary automation: edit them in the lanes or with mixer.setAutomation. One undo step. Refused when the marker starts no section.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "direction",
        "flag": "direction",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "out",
          "in"
        ],
        "description": "Default out."
      }
    ],
    "example": {
      "name": "Fade out from the chorus to the end",
      "argv": [
        "markers",
        "fade-section",
        "m1"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "fade-out-ending",
    "method": "markers.fadeOutEnding",
    "summary": "End the song the way records do: the last section once more, fading out.",
    "description": "Finds the last section that holds clips, plays it once more straight after itself (as `markers.duplicateSection` does, with a marker of the same name) and fades the repeat out on every strip that reaches the mix outputs (as `markers.fadeSection` does). One undo step. It returns the repeat's marker and how many strips got the fade. In the app it is End the song on a repeat that fades out on the timeline's menu. Refused when the song has no markers, when no section holds clips, or when nothing reaches the outputs.",
    "params": [],
    "example": {
      "name": "The chorus once more, fading",
      "argv": [
        "markers",
        "fade-out-ending"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "repeat-lifted",
    "method": "markers.repeatLifted",
    "summary": "Play the last chorus once more, a step higher.",
    "description": "The oldest trick for a last chorus: play it again and take the song up. The section at `id` (left out: the last section whose name starts with Chorus, Refrain or Hook and that holds clips) is played once more right after itself, as `markers.duplicateSection` does, and everything from the repeat to the end of the song moves up by `semitones`: the notes on every pitched track, the chords, and the key where a clock has one, as `markers.transposeSection` does with `key` and `toEnd`. What follows the chorus, an outro for instance, moves later and stays in the new key. Drum tracks and audio clips are repeated but not transposed. One undo step. The app has this on the timeline's menu as Repeat the last chorus. Refused when no section is named for a chorus and no `id` is given, when the marker starts no section, or when the section holds no clips.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The marker of the section to repeat. Left out: the last section named Chorus, Refrain or Hook."
      },
      {
        "name": "semitones",
        "flag": "semitones",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How far up the repeat and what follows go. Default 2, a whole tone."
      }
    ],
    "example": {
      "name": "The chorus once more, a tone up",
      "argv": [
        "markers",
        "repeat-lifted"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "add-intro",
    "method": "markers.addIntro",
    "summary": "Add an intro made of the song's opening bars.",
    "description": "A song that starts at full strength gets a way in: its first `bars` (of the first clock) are played once more before it under a new marker named Intro, and in that copy the drum tracks and the lowest pitched part rest (their clips there are muted, as `markers.muteTrack` does), so the band comes in where the song used to start. Chords, key changes, automation and everything after move later with the song. The marker the song started with moves to where it now starts; a song without one gets a marker named Section there. Nothing is muted when that would leave the intro silent. One undo step. Refused when nothing plays in those bars or the song already starts with a section named Intro.",
    "params": [
      {
        "name": "bars",
        "flag": "bars",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How many bars the intro takes. Default 4."
      }
    ],
    "example": {
      "name": "Two bars of intro without the drums",
      "argv": [
        "markers",
        "add-intro",
        "--bars",
        "2"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "add-bridge",
    "method": "markers.addBridge",
    "summary": "Add a bridge before the last chorus: new bars, chords of the key and a part on every track.",
    "description": "A song of verses and choruses wants to go somewhere else once before the end. This opens an empty section of `bars` bars named Bridge before the marker `before` (left out: the last marker whose name starts with Chorus, Refrain or Hook), as `markers.insertSection` does, so everything from there on moves later. It then writes four chords of the key over it on the first clock, each for a quarter of the bridge, that leave home and end on the chord that leads back: `vi | IV | ii | V` in a major key, `VI | VII | iv | V` in a minor one (`chords` returns them as written, to read or to change with `clocks.writeChords`). Last, every track gets a part from those chords, as `clips.partsFromChords` does, in the song's own style or the `style` asked for; `clips` lists them and is empty when no track could take one. One undo step. `markers.arrangeByName` afterwards lets the drums and the lead sit out of it, and `markers.dynamicsByName` brings it down. The app has this on the timeline's menu as Add a bridge before the last chorus. Refused when no section is named for a chorus and no `before` is given, when the first clock has no key at the marker, or when the key's scale has no such chords.",
    "params": [
      {
        "name": "before",
        "flag": "before",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The marker the bridge leads into. Left out: the last marker named Chorus, Refrain or Hook."
      },
      {
        "name": "bars",
        "flag": "bars",
        "required": false,
        "positional": false,
        "type": "integer",
        "enum": [
          4,
          8,
          16
        ],
        "description": "How long the bridge is. Default 8."
      },
      {
        "name": "style",
        "flag": "style",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "rock",
          "ballad",
          "disco",
          "reggae",
          "bossa",
          "swing",
          "house",
          "hiphop",
          "shuffle",
          "motown",
          "funk",
          "reggaeton",
          "trap",
          "waltz",
          "sixeight",
          "twelveeight",
          "fivefour",
          "seveneight"
        ],
        "description": "The feel the bridge's parts are played in, as on `clips.partsFromChords`. Left out, the bridge is played the way the song's drums already play: a song sketched as a swing tune (`project.fromChart` with `style: swing`) has a drum clip named Ride swing, so its bridge gets the ride, a chord on every beat and a walking bass too. A song whose drum clips carry no stock beat's name gets `rock`."
      }
    ],
    "example": {
      "name": "Four bars before the chorus",
      "argv": [
        "markers",
        "add-bridge",
        "--bars",
        "4"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "add-pre-chorus",
    "method": "markers.addPreChorus",
    "summary": "Add a pre-chorus before every chorus: new bars, chords that climb to the chorus and a part on every track.",
    "description": "A verse that runs straight into its chorus gives the chorus nothing to arrive from. This opens an empty section of `bars` bars named Pre-chorus before every marker whose name starts with Chorus, Refrain or Hook, as `markers.insertSection` does, so everything from each one on moves later. A chorus at the very start of the song, one that follows another chorus, and one that already has a section whose name starts with Pre before it are left alone. Each pre-chorus gets chords of the key on the first clock that climb to the chord leading into the chorus, one a bar: `ii | IV | V | V` in a major key and `iv | VI | VII | V` in a minor one, or `IV | V` and `VI | V` for two bars (`chords` returns them as written). Then every track gets a part from those chords, as `clips.partsFromChords` does, in the song's own style or the `style` asked for; `clips` lists them in song order. One undo step. `markers.buildInto` on a chorus afterwards makes the last bar swell. The app has this on the timeline's menu as Add a pre-chorus before each chorus. Refused when no section is named for a chorus, when none of them can take a pre-chorus, when the first clock has no key there, or when the key's scale has no such chords.",
    "params": [
      {
        "name": "bars",
        "flag": "bars",
        "required": false,
        "positional": false,
        "type": "integer",
        "enum": [
          2,
          4
        ],
        "description": "How long each pre-chorus is. Default 4."
      },
      {
        "name": "style",
        "flag": "style",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "rock",
          "ballad",
          "disco",
          "reggae",
          "bossa",
          "swing",
          "house",
          "hiphop",
          "shuffle",
          "motown",
          "funk",
          "reggaeton",
          "trap",
          "waltz",
          "sixeight",
          "twelveeight",
          "fivefour",
          "seveneight"
        ],
        "description": "The feel the parts are played in, as on `markers.addBridge`. Left out, the style the song's drums already play, else `rock`."
      }
    ],
    "example": {
      "name": "Two bars into the chorus",
      "argv": [
        "markers",
        "add-pre-chorus",
        "--bars",
        "2"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "add-solo",
    "method": "markers.addSolo",
    "summary": "Add a solo before the last chorus: a verse's worth of bars over the verse's chords, with another tune on the lead.",
    "description": "An instrumental turn before the song's last chorus. This opens an empty section named Solo before the marker `before` (left out: the last marker whose name starts with Chorus, Refrain or Hook), as long as the first section whose name starts with Verse, as `markers.insertSection` does, so everything from there on moves later. It writes that verse's chords over it bar for bar (`chords` returns them by name), and every track gets a part from those chords, as `clips.partsFromChords` does, in the song's own style or the `style` asked for. The track that would play the verse's tune again gets another tune instead (the `melody` part's `variation` 5), in a clip named Solo, so the solo is new over harmony the listener already knows. `clips` lists what was written. One undo step. The app has this on the timeline's menu as Add a solo before the last chorus. Refused when no section is named for a verse, when none is named for a chorus and no `before` is given, or when the first verse has no chord at the start of one of its bars.",
    "params": [
      {
        "name": "before",
        "flag": "before",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The marker the solo leads into. Left out: the last marker named Chorus, Refrain or Hook."
      },
      {
        "name": "style",
        "flag": "style",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "rock",
          "ballad",
          "disco",
          "reggae",
          "bossa",
          "swing",
          "house",
          "hiphop",
          "shuffle",
          "motown",
          "funk",
          "reggaeton",
          "trap",
          "waltz",
          "sixeight",
          "twelveeight",
          "fivefour",
          "seveneight"
        ],
        "description": "The feel the solo's parts are played in, as on `markers.addBridge`. Left out, the style the song's drums already play, else `rock`."
      }
    ],
    "example": {
      "name": "A solo over the verse's two bars",
      "argv": [
        "markers",
        "add-solo"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "solo",
    "method": "markers.solo",
    "summary": "A track plays a solo in one section.",
    "description": "What the track plays in the section is cut out at the section's edges and replaced by a tune over the section's chords, busier than the melody sketch's and in eighth notes, in a clip named Solo; everything outside the section stays as it is. With no `track` the one whose name says it carries the tune (lead, melody, solo, flute, vocal, voice) is taken, else the track that sits highest in the section. `variation` picks among eight tunes, so another call with another number gives another solo. `markers.addSolo` opens a new section for one instead, and `project.fromChart` does this for every section a chart calls Solo. Another track that was carrying a tune in the section (a clip named Melody or Solo) rests there, its clips muted as `markers.muteTrack` does; `rests` lists those tracks. One undo step. Refused when the marker starts no section, when no track that plays notes is there to take it, when the track has a clip in the section that is not MIDI, or when no chord sounds in the section.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "track",
        "flag": "track",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The track that plays the solo. Left out: the track named for the tune, else the highest part in the section."
      },
      {
        "name": "variation",
        "flag": "variation",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "Which of the eight tunes, 0 to 7. 5 when left out (the melody sketch uses 0)."
      }
    ],
    "example": {
      "name": "The first track takes a solo over the verse",
      "argv": [
        "markers",
        "solo",
        "m1",
        "--track",
        "drums"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "mute-track",
    "method": "markers.muteTrack",
    "summary": "Silence one track over a section, or bring it back: drop the drums in the intro.",
    "description": "A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The track's clips that cross the section's edges are cut there, and its clips inside the section are muted (or, with `muted: false`, unmuted). The rest of the track plays as before, and nothing is removed, so the part can come back. One undo step; none when the clips were already so. Refused when the marker starts no section.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track to silence in the section."
      },
      {
        "name": "muted",
        "flag": "muted",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "false brings the track back in the section. Default true."
      }
    ],
    "example": {
      "name": "No drums in the chorus",
      "argv": [
        "markers",
        "mute-track",
        "m1",
        "drums"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "break-down",
    "method": "markers.breakDown",
    "summary": "Thin a section to its drums, its drums and bass, or everything but the drums, in one step.",
    "description": "A breakdown, a drum intro or a verse without the kit, set up with one call instead of one `markers.muteTrack` a track. `keep` says which parts go on playing in the section: `drums` (trigger tracks and tracks with a Drum Machine), `rhythm` (the drums and the bass, which is the MIDI track with the lowest notes there, as `markers.sketchSong` tells it), `noDrums` (every part but the drums) or `all` (every track plays again). The other tracks' clips are cut at the section's edges and the pieces inside are muted; clips of the kept tracks that were muted there come back. Nothing is removed. One undo step; none when the section is already so. Refused when the marker starts no section, when `drums` or `rhythm` is asked and no drum track plays there, or when nothing would be left playing.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "keep",
        "flag": "keep",
        "required": true,
        "positional": true,
        "type": "string",
        "enum": [
          "drums",
          "rhythm",
          "noDrums",
          "all"
        ],
        "description": "Which parts go on playing."
      }
    ],
    "example": {
      "name": "The chorus without its drums",
      "argv": [
        "markers",
        "break-down",
        "m1",
        "noDrums"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "stagger",
    "method": "markers.stagger",
    "summary": "Bring a section's tracks in one by one, or take them out one by one.",
    "description": "An intro or an outro in one call. The tracks playing in the section are put in order: the drums, then the bass (the MIDI track with the lowest notes there), then the rest from the top. The section's bars of the first clock are shared out evenly, a whole number of bars a step. With `in` the first track plays from the start and each next one is silent until its step; with `out` the last in that order leaves first and the first plays to the end. Clips are cut at those bar lines and the pieces are muted, as `markers.muteTrack` does; nothing is removed, so `markers.breakDown` with `all` brings every part back. One undo step. Refused when the marker starts no section, when fewer than two tracks play in it or when it is shorter than two bars.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "direction",
        "flag": "direction",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "in",
          "out"
        ],
        "description": "`in` (the default) or `out`."
      }
    ],
    "example": {
      "name": "The other part waits two bars for the kit",
      "argv": [
        "markers",
        "stagger",
        "m1",
        "--direction",
        "in"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "drum-feel",
    "method": "markers.drumFeel",
    "summary": "Put a section's drums in half time or double time, thin them to the kick and snare, or move the hats to the ride.",
    "description": "A half-time chorus or a double-time last verse without rewriting the beat. On each drum track (trigger tracks and tracks with a Drum Machine) the clips are cut at the section's edges, and what they play inside it is changed: `half` spreads it over twice the time, so the first half of each clip fills the clip and the backbeat lands half as often; `double` plays it twice, each time in half the time. A clip written as a pattern keeps its text and gets a cycle twice or half as long; other clips are unlinked and become plain notes. `simple` thins the drums instead: only the kick, rim, snare and clap (notes 35 to 40) and a crash (49, 57) stay, the hats, rides and toms go, and a clip written as a pattern becomes plain notes; a clip that would fall silent or has nothing to lose is left alone, and `clips` is 0 with no undo step when that is all of them. `ride` moves the closed and pedal hi-hats (notes 42 and 44) to the ride cymbal (51) and leaves the rest, which lifts a chorus the way a drummer's right hand does; `clips` is 0 with no undo step when no hi-hat plays there. Both pass over a fill (a clip of a bar or less that runs up to the section's end) and a clip named Crash, so fills and crashes written before stay as they are. The tempo, the other tracks and the drums outside the section stay as they are. One undo step. Refused when the marker starts no section or no drum clip plays in it.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "feel",
        "flag": "feel",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "half",
          "double",
          "simple",
          "ride"
        ],
        "description": "`half` (the default), `double`, `simple` or `ride`."
      }
    ],
    "example": {
      "name": "The chorus in half time",
      "argv": [
        "markers",
        "drum-feel",
        "m1",
        "--feel",
        "half"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "remove-section",
    "method": "markers.removeSection",
    "summary": "Take a section out: the stretch from a marker to the next one, with the marker.",
    "description": "A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The stretch is taken out on every track and what came after moves earlier, as `project.deleteTime` does over that stretch (see it for what moves). The section's marker goes with it. One undo step. Refused when nothing comes after the marker.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      }
    ],
    "example": {
      "name": "Take the verse out",
      "argv": [
        "markers",
        "remove-section",
        "m1"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "move-section",
    "method": "markers.moveSection",
    "summary": "Swap a section with the one after or before it.",
    "description": "A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The section changes places with the one after it (`later`) or before it (`earlier`), on every track, with its clips, automation, chords and key changes; what lies outside the two sections stays where it is. Both markers keep their ids; the clips of the section that ends up later are copies with new ids. One undo step. Refused when there is no section on that side.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "direction",
        "flag": "direction",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "later",
          "earlier"
        ],
        "description": "Which neighbour to swap with. Default `later`."
      }
    ],
    "example": {
      "name": "Put the verse after the chorus",
      "argv": [
        "markers",
        "move-section",
        "m1"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "resize-section",
    "method": "markers.resizeSection",
    "summary": "Make a section twice or half as long.",
    "description": "A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. `double` repeats everything in the section straight after it, on every track, with its clips, automation, chords and key changes, and the section's marker stays, so the section is twice as long. `half` takes the second half out; the cut sits on the bar line of the first clock nearest the middle. What comes after the section moves later or earlier. One undo step.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "length",
        "flag": "length",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "double",
          "half"
        ],
        "description": "`double` (the default) or `half`."
      }
    ],
    "example": {
      "name": "Play the verse twice",
      "argv": [
        "markers",
        "resize-section",
        "m1"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "insert-section",
    "method": "markers.insertSection",
    "summary": "Open an empty section before a marker.",
    "description": "Everything from the marker on moves later by `bars` bars of the first clock, on every track, with clips, automation, chords, key changes and the markers after it, and a new marker starts the gap. Use it to make room for a bridge or a longer intro, then fill it. Tempo and meter changes stay where they are, as with `project.insertTime`. One undo step.",
    "params": [
      {
        "name": "before",
        "flag": "before",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the new section goes in front of."
      },
      {
        "name": "bars",
        "flag": "bars",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How long the new section is. Default 4."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The new marker's name. Default `Section`."
      }
    ],
    "example": {
      "name": "Two bars for a bridge before the chorus",
      "argv": [
        "markers",
        "insert-section",
        "m2",
        "--bars",
        "2",
        "--name",
        "Bridge"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "break-before",
    "method": "markers.breakBefore",
    "summary": "Silence the last beat or bar before a marker, so its section lands harder.",
    "description": "A break is the oldest trick for making a chorus hit: everything stops just before it. This clears the last bar (or, with `length` `beat`, the last beat) of the first clock before the marker. With `length` `stop` the last bar keeps its first beat and the rest of it is cleared, so everyone lands on beat one together and then leaves a gap (the undo step is then named \"Stop before a section\"). `tracks` picks what stops: `all` (the default), `drums` (only trigger tracks and tracks with the Drum Machine, so the band plays on without them) or `others` (everything but the drums, which play the bar alone). Clips are cut at the edges and what lies inside is removed, as `clips.clear` does, so reverb and delay tails still ring into the gap; automation and the marker stay. One undo step. `removed` is how many clips or pieces went: 0 when nothing played there, and then no undo step is taken.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the break leads into."
      },
      {
        "name": "length",
        "flag": "length",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "beat",
          "bar",
          "stop"
        ],
        "description": "How much goes silent: the last `bar`, the last `beat`, or with `stop` the last bar after its first beat. Default bar."
      },
      {
        "name": "tracks",
        "flag": "tracks",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "all",
          "drums",
          "others"
        ],
        "description": "What stops. Default all."
      }
    ],
    "example": {
      "name": "A bar of silence before the chorus",
      "argv": [
        "markers",
        "break-before",
        "m2"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "fill-before",
    "method": "markers.fillBefore",
    "summary": "Write a drum fill into the bar before a marker, or before every marker.",
    "description": "The drummer's way of announcing a section: the bar that ends at the marker, on a drum track, is replaced by a one-bar fill written as a pattern clip, so it can be edited as text afterwards (`clips.setPattern`). With no `id` every marker that is not at the start gets one and the fills take turns, so no two sections in a row start alike. A break or a stop is left alone then: where the drums were cut off within the two bars before a marker and none of their clips reaches its last beat (`markers.breakBefore` leaves it so), no fill is written, and `clips` can be empty; name the marker to write one there anyway. `track` is a trigger track or one with the Drum Machine; left out, the first such track is taken. What the track held in that bar is cleared first, as `tracks.clearTime` does; other tracks are untouched. One undo step. The app has this on a marker's menu as Add a drum fill before this section. Refused when there is no drum track, when `track` is not one, or when no marker has a bar before it.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The marker the fill leads into. Left out: every marker after the start."
      },
      {
        "name": "track",
        "flag": "track",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The drum track. Left out: the first trigger track or track with the Drum Machine."
      },
      {
        "name": "fill",
        "flag": "fill",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "snareRoll",
          "tomRun",
          "buildUp",
          "lastBeat"
        ],
        "description": "Which fill. Left out: they take turns in this order."
      }
    ],
    "example": {
      "name": "A tom run into the chorus",
      "argv": [
        "markers",
        "fill-before",
        "--id",
        "m1",
        "--fill",
        "tomRun"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "crash",
    "method": "markers.crash",
    "summary": "Put a crash cymbal on the first beat of a section, or of every section.",
    "description": "The other half of announcing a section: after the fill, the crash. On a drum track the first beat after the marker gets a crash cymbal (note 49), and what the drums already played in that beat stays under it, in a one-beat clip named Crash; the rest of the track is untouched. With no `id` every marker gets one where the drums come in on that beat, so an intro without drums stays quiet, and a section that already starts with a crash is left alone: `clips` is then empty, `track` null and nothing changes. `track` is a trigger track or one with the Drum Machine; left out, the first such track is taken. One undo step. The app has this on a marker's menu as A crash cymbal on. Refused when there is no drum track, when `track` is not one, or when the one section named by `id` already starts with a crash. `markers.fillBefore` writes the fill that leads into it.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The marker whose section starts with the crash. Left out: every marker where the drums play on the first beat."
      },
      {
        "name": "track",
        "flag": "track",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The drum track. Left out: the first trigger track or track with the Drum Machine."
      }
    ],
    "example": {
      "name": "A crash where the chorus starts",
      "argv": [
        "markers",
        "crash",
        "--id",
        "m1"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "turnaround",
    "method": "markers.turnaround",
    "summary": "Turn the bar before a section to the chord that pulls into it.",
    "description": "The harmony's way of setting a section up. The last bar of the first clock before the marker gets the dominant seventh of the chord the section starts on (the chord sounding at the marker, or on a clock without chords the tonic of the key there): G7 before a chorus that starts on C. Chords that were written inside that bar are replaced, the section's first chord is written at the marker when none starts there, and with `fit` (the default) the pitched parts playing in that bar have their notes moved onto the new chord, as `clocks.fitParts` does. One undo step. Refused when the marker is at the start, when the clock has neither chords nor a key, or when the bar already holds that dominant in any colour (G13 or G7b9 before C is left as it is).",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "fit",
        "flag": "fit",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Move the notes the parts play in that bar onto the new chord. Default true."
      }
    ],
    "example": {
      "name": "G7 before a chorus on C",
      "argv": [
        "markers",
        "turnaround",
        "m1"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "set-chords",
    "method": "markers.setChords",
    "summary": "Give one section other chords, and move its parts onto them.",
    "description": "Try a different progression under a chorus without touching the rest of the song. `chords` is written bar by bar, separated by `|`, by name (`C G | Am | F`) or by their place in the key at the marker (`I | V | vi | IV`, as `clocks.writeChords` reads them). It is repeated to fill the section's bars on the first clock and cut where the section ends, replacing the chords that were there; the chords before and after stay. With `fit` (the default) the notes the pitched parts play in the section are moved onto the new chords, as `clocks.fitParts` does, so the bass, the chords and the tune follow; drums are left. One undo step (\"Section chords\"). `chords` in the result is every bar as written. The app has this on a marker's menu as Other chords for this section, with progressions of the key to pick from. Refused when the marker starts no section, the section is shorter than a bar, or the text is not chords (places in a key need a key).",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "chords",
        "flag": "chords",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The progression, bar by bar. It repeats until the section is full."
      },
      {
        "name": "fit",
        "flag": "fit",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Move the notes the pitched parts play in the section onto the new chords. Default true."
      }
    ],
    "example": {
      "name": "A chorus on IV I V vi",
      "argv": [
        "markers",
        "set-chords",
        "m1",
        "IV | I | V | vi"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "pickup",
    "method": "markers.pickup",
    "summary": "Lead one track into a section: three notes that walk up to its first note there.",
    "description": "A pickup is the few notes a player adds before the bar line so a section does not start cold. The track gets three eighth notes in the last beat and a half before the marker, walking up the scale into the first note it plays in the section (the top note when it starts on a chord; the note must start within the section's first bar). The scale is the key at the marker, or on a clock without a key the major or minor scale of the chord sounding there. What the track played in that beat and a half is cut away, and the notes go in a new clip named \"Pickup\", a little softer than the note they lead to. One undo step. Refused for a track that is not a pitched MIDI track, when the track plays nothing in the section's first bar, when there is no room before the marker, and when the clock has neither a key nor chords.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The pitched MIDI track that plays the pickup."
      }
    ],
    "example": {
      "name": "Walk up to the chorus's first note",
      "argv": [
        "markers",
        "pickup",
        "m1",
        "drums"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "build-into",
    "method": "markers.buildInto",
    "summary": "Make the bars before a marker grow louder, so its section arrives on a build.",
    "description": "The opposite of a break: the music swells into the section. The notes in the last `bars` bars (1 to 4, default 1) of the first clock before the marker get louder as the marker comes closer, from 55 percent of their velocity at the start of the stretch to 110 percent just before the marker. MIDI clips there are cut at the stretch's edges and a linked piece is unlinked, so the same clip elsewhere stays as it was; clips written as a pattern and audio clips are left alone. One undo step. `notes` is how many notes changed: 0 when no notes play there, and then no undo step is taken. Calling it again deepens the build.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the build leads into."
      },
      {
        "name": "bars",
        "flag": "bars",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How many bars the build takes. Default 1."
      }
    ],
    "example": {
      "name": "The bar before the chorus grows louder",
      "argv": [
        "markers",
        "build-into",
        "m2"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "scale-velocities",
    "method": "markers.scaleVelocities",
    "summary": "Make a whole section play softer or louder.",
    "description": "Dynamics by section: a verse that sits under its chorus, a last chorus that lifts. Every note in the section (from the marker to the next one, or to the end of the last clip) has its velocity multiplied by `factor`, kept between 0.02 and 1: 0.8 is a little softer, 0.6 much softer, 1.25 louder. MIDI clips are cut at the section's edges and a linked piece is unlinked, so the same clip in another section stays as it was; clips written as a pattern and audio clips are left alone (for those, use `markers.fadeSection` or a gain lane). One undo step. `notes` is how many notes changed: 0 when no notes play there, and then no undo step is taken. For a swell over a bar or two, see `markers.buildInto`.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "factor",
        "flag": "factor",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "What each velocity is multiplied by: under 1 softer, over 1 louder."
      }
    ],
    "example": {
      "name": "The verse plays softer",
      "argv": [
        "markers",
        "scale-velocities",
        "m1",
        "0.8"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "double-octave",
    "method": "markers.doubleOctave",
    "summary": "Double a section's parts an octave up.",
    "description": "A chorus that should sound bigger than the verse before it, without adding a track: every note the chosen parts play in the section gets a copy an octave above, at four fifths of its velocity. A note that already has its octave above at the same moment, or is itself the upper note of such a pair, is left alone, so calling again adds nothing. Clips are cut at the section's edges and unlinked; clips written as a pattern and looped clips stay as they are. One undo step. `notes` is how many were added: 0 when there was nothing to double, and then no undo step is taken. Refused when the marker starts no section or a named track is a drum track or holds no MIDI.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "tracks",
        "flag": "tracks",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Only these tracks are doubled. Left out, every pitched MIDI track whose notes in the section average C3 (48) or higher, so the bass stays single."
      }
    ],
    "example": {
      "name": "The verse's notes get their octave above",
      "argv": [
        "markers",
        "double-octave",
        "m1"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "swap-parts",
    "method": "markers.swapParts",
    "summary": "Two tracks trade what they play in one section.",
    "description": "The keys take the guitar's line for the bridge and the guitar takes the keys' part: both tracks' clips are cut at the section's edges and the pieces inside change tracks, while everything outside the section stays where it is. A track with nothing in the section simply receives the other one's part. `tracks.swapClips` does the same over the whole song. One undo step. `clips` is how many clips changed tracks. Refused when the marker starts no section, when the tracks do not hold MIDI or follow different clocks, when one is a drum track and the other plays notes, or when neither has a clip in the section.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "One of the two tracks."
      },
      {
        "name": "with",
        "flag": "with",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track it trades with."
      }
    ],
    "example": {
      "name": "A new keys track takes the first track's line for the verse",
      "argv": [
        "markers",
        "swap-parts",
        "m1",
        "drums",
        "t3"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "turn-chords",
    "method": "markers.turnChords",
    "summary": "Play a section's chords in another shape.",
    "description": "A second verse that should not sound like the first, with the harmony unchanged: the chords the chosen parts play in the section are turned as `clips.turnChords` does. `up` and `down` move each chord one inversion (the lowest note goes up an octave, or the highest comes down), `open` spreads each chord by dropping its second note from the top an octave, `close` brings each back within an octave, and `smooth` moves each chord the least from the one before it. Single notes are not chords and stay, so a bass line or a melody is untouched. Clips are cut at the section's edges and unlinked; clips written as a pattern and looped clips stay as they are. One undo step. `notes` is how many moved: 0 when no chord plays in the section, and then no undo step is taken. Refused when the marker starts no section or a named track is a drum track or holds no MIDI.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "direction",
        "flag": "direction",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "up",
          "down",
          "smooth",
          "open",
          "close"
        ],
        "description": "`up`, `down`, `smooth`, `open` or `close`. Default `up`."
      },
      {
        "name": "tracks",
        "flag": "tracks",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Only these tracks. Left out, every pitched MIDI track."
      }
    ],
    "example": {
      "name": "The verse's chord one inversion higher",
      "argv": [
        "markers",
        "turn-chords",
        "m1"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "sketch-song",
    "method": "markers.sketchSong",
    "summary": "Turn one section into the sketch of a whole song.",
    "description": "Start from a loop with every part playing, marked as a section. Five copies follow it and the six sections are named Intro, Verse, Chorus, Breakdown, Chorus and Outro, with parts sitting out: no drums and no bass in the intro, no lead in the verse, no drums and no lead in the breakdown, no drums in the outro. A part sits out by having its clips in that section muted, the way `markers.muteTrack` does it, so `markers.muteTrack` brings it back or sends another out. Drums are trigger tracks and tracks with a Drum Machine; the bass is the MIDI track with the lowest notes and the lead the one with the highest, when enough other parts remain. A section is never left silent. That is the form `song`. `long` gives eight sections (Intro, Verse, Chorus, Verse, Chorus, Bridge, Chorus, Outro; the bridge plays without drums or lead) and `dance` seven (Intro, Build, Drop, Break, Build, Drop, Outro), where the bass waits for each drop, the lead joins in the builds and the break has no drums. What came after the section moves later. Refused when fewer than two tracks have clips in the section. One undo step. With `sections` the layout is your own: one copy of the section per name, in order (`[\"Intro\", \"Verse\", \"Pre-chorus\", \"Chorus\", \"Solo\", \"Chorus\", \"Outro\"]`), with parts sitting out by the word each name starts with (Intro, Verse, Breakdown, Bridge, Break, Build, Pre, Outro, Ending, as `markers.arrangeByName` reads them); any other name, such as Chorus or Solo, keeps every part, and sections of one name share a colour. When the clock has a key and the section has chords, a section named Pre-chorus takes chords that climb to the one leading home (ii, IV, V, V in a major key) and a Bridge the bridge's (vi, IV, ii, V), with the parts moved onto them as `markers.setChords` does, and in a section named Solo the lead plays a tune of its own as `markers.solo` writes it; the stock forms follow the same rule. In the app this is A form of your own on the same menu.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker the section starts at."
      },
      {
        "name": "form",
        "flag": "form",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "song",
          "long",
          "dance"
        ],
        "description": "The layout of the song. Default song."
      },
      {
        "name": "sections",
        "flag": "sections",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "A layout of your own in place of `form`: the names of the sections in order, 2 to 24 of them. Parts sit out by the word each name starts with, as `markers.arrangeByName` reads them."
      }
    ],
    "example": {
      "name": "A loop becomes six sections",
      "argv": [
        "markers",
        "sketch-song",
        "m1"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "arrange-by-name",
    "method": "markers.arrangeByName",
    "summary": "Let parts sit out in each section by what the section is called.",
    "description": "For a song whose parts all play from start to end (a chart written with `clocks.writeChart` and a part on every track from `clips.partsFromChords`): the sections' names say who sits out where, as `markers.sketchSong` arranges its sections. A section whose marker's name starts with one of these words, in any case, loses parts: Intro has no drums and no bass; Verse has no lead; Breakdown, Bridge and Break have no drums and no lead; Build and Pre (as in Pre-chorus) have no bass; Outro and Ending have no drums. Chorus, Hook, Drop, Refrain and names it does not know keep everything. The parts are told over the whole song: the drum tracks, the pitched MIDI track with the lowest notes (a mean under C3) as the bass, and the one with the highest as the lead, when a third pitched part is left to carry a verse. A part's clips are cut at the section's edges and muted there, as `markers.muteTrack` does, so nothing is removed. Parts are only taken out, never brought back, and a section is never left silent, so calling it again changes nothing. One undo step; none when nothing changes. Refused with 1004 when no marker with a name starts a section or fewer than two tracks play.",
    "params": [],
    "example": {
      "name": "The bass waits for the chorus",
      "argv": [
        "markers",
        "arrange-by-name"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "dynamics-by-name",
    "method": "markers.dynamicsByName",
    "summary": "Set how hard each section plays by what the section is called.",
    "description": "A song whose every section is played at one strength sounds flat however it is arranged. This reads the section names (the word each starts with, in any case) and sets the note velocities to match: the choruses are the measure, as is any section whose name says nothing (a Chorus, Refrain, Hook or Drop is never changed), a Pre-chorus or Build plays at 0.9 of them, a Verse at 0.82, a Bridge at 0.78, an Intro, Outro or Ending at 0.75 and a Breakdown or Break at 0.72. Each such section's notes are scaled by one `gain`, so the accents inside it keep their shape, as `markers.scaleVelocities` does for one section. A section already within a few percent of its level is left alone, so calling it again changes nothing: `notes` is then 0 and no undo step is made. Only plain notes move: clips written as a pattern stay as they are, and so do audio clips. One undo step. The app has this on the timeline's menu as Play the sections softer or louder by their names. Refused when no section name has a level below the chorus's, or when no section at full level holds notes to measure against. `markers.arrangeByName` is the companion that lets parts sit out.",
    "params": [],
    "example": {
      "name": "The verse comes down under the chorus",
      "argv": [
        "markers",
        "dynamics-by-name"
      ]
    }
  },
  {
    "namespace": "markers",
    "verb": "vary-by-name",
    "method": "markers.varyByName",
    "summary": "Set the verses and the last chorus apart by their names.",
    "description": "Parts written from a chart play every verse alike and every chorus alike. This uses the section tools in one step, going by the names of the markers: every section named Verse has its drums thinned to the kick and snare (`simpleDrums`, as `markers.drumFeel` with `simple`); a later Verse whose pitched parts play note for note what the first Verse plays has its chords turned an inversion higher (`turnedChords`, as `markers.turnChords`); every section named Chorus, Refrain or Hook has its hi-hats moved to the ride cymbal (`rideCymbal`, as `markers.drumFeel` with `ride`); and when two or more sections are so named, the last of them gets a stop in the bar before it (`stop`, as `markers.breakBefore` with `stop`) and its parts doubled an octave up (`doubled`, as `markers.doubleOctave`). `sections` lists each change made, in order. Calling it again finds nothing left to do: `sections` is then empty and no undo step is taken. One undo step otherwise. Refused when no section is named for a verse or a chorus.",
    "params": [],
    "example": {
      "name": "The verse's drums come down to the kick and snare",
      "argv": [
        "markers",
        "vary-by-name"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "controls",
    "method": "mixer.controls",
    "summary": "List a strip's controls: its faders, knobs and toggles, with their units and values.",
    "description": "Audio and MIDI tracks have gain (dB), pan, mute, solo and a knob per send in use; buses and master gain, pan and mute; VCA groups gain and mute. An extension's track kind declares its own list, and any parameter can be pinned.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The strip."
      }
    ],
    "example": {
      "name": "A synth track's controls",
      "argv": [
        "mixer",
        "controls",
        "bells"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "set-control",
    "method": "mixer.setControl",
    "summary": "Move a control. Follows link groups; undoable; values outside the range are clamped.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The strip."
      },
      {
        "name": "control",
        "flag": "control",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The control's id, from mixer.controls."
      },
      {
        "name": "value",
        "flag": "value",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "The new value, in the control's range (toggles: min or max)."
      }
    ],
    "example": {
      "name": "Pull the bells down to half",
      "argv": [
        "mixer",
        "set-control",
        "bells",
        "gain",
        "0.5"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "pin-control",
    "method": "mixer.pinControl",
    "summary": "Add a control to a strip: a knob for any parameter of its instruments and effects, or any target.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The strip."
      },
      {
        "name": "control",
        "flag": "control",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The control."
      }
    ],
    "example": {
      "name": "Put the synth's tone on the strip",
      "argv": [
        "mixer",
        "pin-control",
        "bells",
        "{\"target\":\"param:0:tone\"}"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "unpin-control",
    "method": "mixer.unpinControl",
    "summary": "Remove a pinned control.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The strip."
      },
      {
        "name": "control",
        "flag": "control",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The control's id, from mixer.controls."
      }
    ],
    "example": {
      "name": "Take the tone knob off again",
      "argv": [
        "mixer",
        "unpin-control",
        "bells",
        "param:0:tone"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "declare-controls",
    "method": "mixer.declareControls",
    "summary": "Give a track its own controls, replacing the built-in ones: what an extension's track kind uses.",
    "description": "Values of port: and value: targets are kept with the project and handed to the extension that owns the port. Not undoable; the declaring extension sets them again when it starts.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The strip."
      },
      {
        "name": "controls",
        "flag": "controls",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The controls, first fader is the main one unless one says main."
      }
    ],
    "example": {
      "name": "A light: intensity in percent",
      "argv": [
        "mixer",
        "declare-controls",
        "bells",
        "[{\"id\":\"intensity\",\"label\":\"Intensity\",\"kind\":\"fader\",\"unit\":\"%\",\"min\":0,\"max\":100,\"target\":\"port:dmx:1\"}]"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "groups",
    "method": "mixer.groups",
    "summary": "List every group, parents before their children.",
    "params": [],
    "example": {
      "name": "A new project's Main group",
      "argv": [
        "mixer",
        "groups"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "add-group",
    "method": "mixer.addGroup",
    "summary": "Group tracks and groups: a new group goes where its members went (if they agree, else into the main group) and they move into it.",
    "params": [
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Shown on its strip."
      },
      {
        "name": "kind",
        "flag": "kind",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "sum",
          "vca",
          "link"
        ],
        "description": "sum (default): the children's audio runs through the group's effects and fader. vca: no audio of its own; its fader scales the children. link: a vca group with link on, so the children move together."
      },
      {
        "name": "members",
        "flag": "members",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Tracks and groups to put in it."
      }
    ],
    "example": {
      "name": "A drum group",
      "argv": [
        "mixer",
        "add-group",
        "--name",
        "Drums",
        "--members",
        "[\"drums\",\"bells\"]"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "update-group",
    "method": "mixer.updateGroup",
    "summary": "Change a group: name, kind, link, members, where it goes, its port, fader, pan, mute, intensity and colour.",
    "description": "Members not listed move out to where the group goes; listed ones move in.",
    "params": [
      {
        "name": "group",
        "flag": "group",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The group."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "New name."
      },
      {
        "name": "members",
        "flag": "members",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Its children: listed strips move in, others move out to where the group goes."
      },
      {
        "name": "gain",
        "flag": "gain",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Fader, linear 0 to 4."
      },
      {
        "name": "muted",
        "flag": "muted",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Mute the group (and so everything inside)."
      },
      {
        "name": "colour",
        "flag": "colour",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "0 to 5."
      },
      {
        "name": "kind",
        "flag": "kind",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "sum",
          "vca"
        ],
        "description": "sum or vca."
      },
      {
        "name": "link",
        "flag": "link",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Children move together."
      },
      {
        "name": "output",
        "flag": "output",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Where it goes."
      },
      {
        "name": "port",
        "flag": "port",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Signal port for signal tracks inside that have none; empty for none."
      },
      {
        "name": "pan",
        "flag": "pan",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "-1 to 1 (sum groups)."
      },
      {
        "name": "intensity",
        "flag": "intensity",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "0 to 1: scales the level lanes of signal tracks inside."
      }
    ],
    "example": {
      "name": "Pull a group down",
      "argv": [
        "mixer",
        "update-group",
        "g1",
        "--gain",
        "0.5"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "duplicate-group",
    "method": "mixer.duplicateGroup",
    "summary": "Make a second copy of a group with everything inside it.",
    "description": "The copy holds a copy of every track in the group, with its clips, sounds, settings, sends and automation, and of every group nested in it. It goes where the original goes. Names get the next free number (`Drums 2`), and the copied tracks sit after the group's last track. Clips are copies with ids of their own. One undo step. Use it to try another arrangement of a whole section of the band, or to layer a second set of the same parts.",
    "params": [
      {
        "name": "group",
        "flag": "group",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The group."
      },
      {
        "name": "clips",
        "flag": "clips",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "False for the same tracks with no clips. Default true."
      }
    ],
    "example": {
      "name": "A second drum group",
      "argv": [
        "mixer",
        "duplicate-group",
        "g1"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "remove-group",
    "method": "mixer.removeGroup",
    "summary": "Remove a group: its children move to where it went; sends to it turn off.",
    "params": [
      {
        "name": "group",
        "flag": "group",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The group."
      }
    ],
    "example": {
      "name": "Remove a group",
      "argv": [
        "mixer",
        "remove-group",
        "g1"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "learn",
    "method": "mixer.learn",
    "summary": "Learn: the next MIDI control change or OSC message Signalbox receives will move this control. No strip cancels.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The strip; leave out to cancel learning."
      },
      {
        "name": "control",
        "flag": "control",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The control's id, from mixer.controls."
      }
    ],
    "example": {
      "name": "Learn the bells' fader",
      "argv": [
        "mixer",
        "learn",
        "--strip",
        "bells",
        "--control",
        "gain"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "osc-control",
    "method": "mixer.oscControl",
    "summary": "Move the control that has learned an OSC address, or teach the address to the control that is waiting to learn.",
    "description": "OSC learn. Any OSC message Signalbox receives at an address that is not one of its own (so not under `/signalbox/`) arrives here with its first number as the value: a fader on a phone or tablet layout sends `/1/fader1 0.5`, say. While a control is waiting to learn (`mixer.learn`, or MIDI learn in the app) the address becomes its source, in place of any MIDI controller it had. After that a value from 0 to 1 moves the control over its whole range, and a toggle is on from 0.5 up. Learned addresses are saved with the project, show as `osc /1/fader1` in `mixer.controls`, and `mixer.unlearn` forgets them. Call this method directly to move learned controls from an extension.",
    "params": [
      {
        "name": "address",
        "flag": "address",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The OSC address, starting with a slash."
      },
      {
        "name": "value",
        "flag": "value",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Where the fader is, from 0 to 1. A button sends 1 for down and 0 for up."
      }
    ],
    "example": {
      "name": "A fader nothing has learned yet",
      "argv": [
        "mixer",
        "osc-control",
        "/1/fader1",
        "--value",
        "0.5"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "unlearn",
    "method": "mixer.unlearn",
    "summary": "Forget the MIDI control learned for a control.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The strip."
      },
      {
        "name": "control",
        "flag": "control",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The control's id, from mixer.controls."
      }
    ]
  },
  {
    "namespace": "mixer",
    "verb": "meters",
    "method": "mixer.meters",
    "summary": "Read every strip's meters, each sum group's loudness and the mix outputs' loudness.",
    "description": "Poll it 10 to 30 times a second for a live display. Levels are dBFS; loudness is LUFS. Sum groups carry a loudness object (vca groups have no audio of their own); loudness is the mix outputs'.",
    "params": [],
    "example": {
      "name": "Meters before playing",
      "argv": [
        "mixer",
        "meters"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "reset-meters",
    "method": "mixer.resetMeters",
    "summary": "Clear the clip lights and start the loudness measurements again: every one, or one strip's.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Only this one: \"mix\" for the mix outputs, or a sum group's id. Leave out for every meter."
      }
    ],
    "example": {
      "name": "Start measuring again",
      "argv": [
        "mixer",
        "reset-meters"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "loudness",
    "method": "mixer.loudness",
    "summary": "Read the full loudness meter of the mix outputs or of a sum group.",
    "description": "Integrated loudness, loudness range and the maxima count from the last mixer.resetMeters for that strip (or for every strip). Tracks and vca groups have no loudness meter.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "\"mix\" (the default) for the mix outputs, or a sum group's id (\"master\" is the main group)."
      }
    ],
    "example": {
      "name": "The main group before playing",
      "argv": [
        "mixer",
        "loudness",
        "--strip",
        "main"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "spectrum",
    "method": "mixer.spectrum",
    "summary": "Read the spectrum of the mix outputs, a sum group or a track, now.",
    "description": "How much of each pitch range is in the signal over the last 4096 samples (85 ms at 48 kHz): one level per band, in dBFS, with the bands spaced evenly in pitch from 20 Hz to 20 kHz. Each band reads its strongest frequency, so a full-scale sine reads 0 and silence -120. Read it a few times a second to draw an analyzer. A track's spectrum is taken after its effects and before its fader, so it does not move with the volume. Vca groups have no spectrum.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "\"mix\" (the default) for the mix outputs, a sum group's id or a track's id."
      },
      {
        "name": "bands",
        "flag": "bands",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "How many bands, 8 to 256 (other values are brought into that range)."
      }
    ],
    "example": {
      "name": "Eight bands of the main group before playing",
      "argv": [
        "mixer",
        "spectrum",
        "--strip",
        "main",
        "--bands",
        "8"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "set-slot-bypass",
    "method": "mixer.setSlotBypass",
    "summary": "Bypass a slot, or bring it back.",
    "description": "A bypassed effect passes its input through and is not run; a bypassed instrument goes silent. The change glides over about 10 ms. Undoable.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track, bus or \"master\"."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "Track slots 0 (instrument) and up, bus slots 0 and up."
      },
      {
        "name": "bypass",
        "flag": "bypass",
        "required": true,
        "positional": true,
        "type": "boolean",
        "description": "True to bypass."
      }
    ],
    "example": {
      "name": "Bypass the bells' instrument",
      "argv": [
        "mixer",
        "set-slot-bypass",
        "bells",
        "0",
        "true"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "set-slot-mix",
    "method": "mixer.setSlotMix",
    "summary": "Set how much of a slot's effect to hear (wet/dry).",
    "description": "Glides over about 10 ms. Has no effect on an instrument slot. Undoable.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track, bus or \"master\"."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "Track slots 0 (instrument) and up, bus slots 0 and up."
      },
      {
        "name": "mix",
        "flag": "mix",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "0 (dry: the effect's input) to 1 (wet: its output, the default)."
      }
    ],
    "example": {
      "name": "Half wet on the first insert",
      "argv": [
        "mixer",
        "set-slot-mix",
        "bells",
        "1",
        "0.5"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "set-slot-sidechain",
    "method": "mixer.setSlotSidechain",
    "summary": "Make a slot's effect listen to another track or to an audio input (sidechain).",
    "description": "Connects the key input of the device in a slot (a compressor, a gate, any effect that takes a key) to a track: the device then reacts to that track's signal instead of its own, so a bass can duck under a kick or music under a voice. The key is the source track after its own effects and before its fader, so a muted track still works as a key. An empty source disconnects it. Strip.slotTakesSidechain says which slots hold a device that listens to a key; the setting is kept on any slot. A source is a track, a group that sums its tracks, or a hardware audio input written `in:1` up to `in:32`. A group keys with everything inside it after the group's own effects and before its fader (all the drums at once); a track hears a group one audio block late, a few milliseconds. What comes in on an input keys the device directly, with no track needed, so a talk microphone can duck the music (an input the audio device does not have is silence). A VCA group has no audio and is refused; removing a group disconnects what listened to it. A track cannot listen to itself, and a loop of tracks listening to each other is refused. Undoable.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track, bus or \"master\"."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "Track slots 0 (instrument) and up, bus slots 0 and up."
      },
      {
        "name": "source",
        "flag": "source",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The id of the track to listen to, \"in:N\" for audio input N, or \"\" for none."
      }
    ],
    "example": {
      "name": "The bells' first insert listens to the drums",
      "argv": [
        "mixer",
        "set-slot-sidechain",
        "bells",
        "1",
        "drums"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "move-slot",
    "method": "mixer.moveSlot",
    "summary": "Move an effect to another position in a strip's chain.",
    "description": "Track inserts are slots 1 and up (the instrument in slot 0 stays put); bus and master slots are 0 and up. Bypass, mix, parameter values, automation and pinned controls move with their effect. The effects that move are reloaded. Undoable.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track, bus or \"master\"."
      },
      {
        "name": "from",
        "flag": "from",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot to move."
      },
      {
        "name": "to",
        "flag": "to",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "Where it goes; the slots between shift over."
      }
    ],
    "example": {
      "name": "Move the first insert to the end",
      "argv": [
        "mixer",
        "move-slot",
        "bells",
        "1",
        "4"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "remove-slot",
    "method": "mixer.removeSlot",
    "summary": "Take a slot out of a strip's effect chain.",
    "description": "The slots after it shift down one, with their bypass, mix, parameter values, automation and pinned controls; automation and controls of the removed effect go with it. Those effects keep running without a reload. A chain never gets shorter than the default (track slots 0 to 4, bus slots 0 to 3): an empty slot is added at the end instead. The instrument (track slot 0) can only be emptied with slots.set. Undoable.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track, bus or \"master\"."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot to take out: 1 and up on tracks, 0 and up on buses."
      }
    ],
    "example": {
      "name": "Remove the first insert",
      "argv": [
        "mixer",
        "remove-slot",
        "bells",
        "1"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "modulator-types",
    "method": "mixer.modulatorTypes",
    "summary": "List the modulator types and the settings each has.",
    "description": "The same types run inside racks (racks.set) and on strips (mixer.setModulators).",
    "params": [],
    "example": {
      "name": "The types",
      "argv": [
        "mixer",
        "modulator-types"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "modulators",
    "method": "mixer.modulators",
    "summary": "Read the modulators of a track or group.",
    "description": "Modulators move a strip's gain, pan, sends and any parameter of its devices by themselves: an LFO on a filter cutoff, an envelope from the notes on a plugin's drive, a follower that ducks one track under another, a light show's curve lane opening a reverb send. They run with the audio, once per block, and add to the hand-set or automated value without changing it. See docs/MODULATION.md.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track or group."
      }
    ],
    "example": {
      "name": "A track with none",
      "argv": [
        "mixer",
        "modulators",
        "bells"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "set-modulators",
    "method": "mixer.setModulators",
    "summary": "Replace the modulators of a track or group.",
    "description": "Sets the whole list (at most 16). A modulator without an id is new and gets one. Settings a type does not have are dropped and the rest kept in range; routes with amount 0 are dropped. Undoable.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track or group."
      },
      {
        "name": "modulators",
        "flag": "modulators",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The modulators, in order."
      }
    ],
    "example": {
      "name": "A slow LFO on the pan and an envelope on the gain",
      "argv": [
        "mixer",
        "set-modulators",
        "bells",
        "[{\"type\":\"lfo\",\"settings\":{\"sync\":0,\"rate\":0.5},\"routes\":[{\"target\":\"pan\",\"amount\":0.6}]},{\"type\":\"envelope\",\"routes\":[{\"target\":\"gain\",\"amount\":0.5}]}]"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "add-modulator",
    "method": "mixer.addModulator",
    "summary": "Add a modulator to a track or group.",
    "description": "Adds one with default settings and no routes; point it at something with mixer.routeModulator. The result's id is the new modulator's. Undoable.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track or group."
      },
      {
        "name": "type",
        "flag": "type",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "lfo, random, steps, envelope, follower or signal."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "A name to show."
      },
      {
        "name": "source",
        "flag": "source",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "follower: the track or group to listen to. signal: \"TRACK:LANE\" to follow."
      }
    ],
    "example": {
      "name": "An LFO on the bells",
      "argv": [
        "mixer",
        "add-modulator",
        "bells",
        "lfo"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "remove-modulator",
    "method": "mixer.removeModulator",
    "summary": "Remove a modulator.",
    "description": "What it moved goes back to where each control sits. Undoable.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track or group."
      },
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The modulator's id, as in mixer.modulators."
      }
    ],
    "example": {
      "name": "Remove the LFO",
      "argv": [
        "mixer",
        "remove-modulator",
        "bells",
        "m1"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "set-modulator-setting",
    "method": "mixer.setModulatorSetting",
    "summary": "Change one setting of a modulator.",
    "description": "Like turning a device's knob: takes effect at once and is not an undo step of its own. mixer.modulatorTypes lists the settings.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track or group."
      },
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The modulator's id, as in mixer.modulators."
      },
      {
        "name": "setting",
        "flag": "setting",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The setting's id: on, depth, rate, division, shape, s1..."
      },
      {
        "name": "value",
        "flag": "value",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Kept within the setting's range."
      }
    ],
    "example": {
      "name": "Two cycles a second",
      "argv": [
        "mixer",
        "set-modulator-setting",
        "bells",
        "m1",
        "rate",
        "2"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "route-modulator",
    "method": "mixer.routeModulator",
    "summary": "Point a modulator at a control, or change how far it moves it.",
    "description": "Adds or changes the route from a modulator to a target with an amount from -1 to 1; amount 0 takes the route away. A parameter target must exist on the strip now. Undoable.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track or group."
      },
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The modulator's id, as in mixer.modulators."
      },
      {
        "name": "target",
        "flag": "target",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "gain, pan, send:N, param:SLOT:ID or intensity:GROUP."
      },
      {
        "name": "amount",
        "flag": "amount",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "-1 to 1; 0 removes the route."
      }
    ],
    "example": {
      "name": "The LFO moves the pan",
      "argv": [
        "mixer",
        "route-modulator",
        "bells",
        "m1",
        "pan",
        "0.5"
      ]
    }
  },
  {
    "namespace": "kinds",
    "verb": "list",
    "method": "kinds.list",
    "summary": "List the track kinds: bundled ones (audio, midi, signal, trigger), packages from the kinds folder and ones registered by extensions.",
    "description": "A kind says what a track holds and how it is edited; it is not the place for a sound (see kinds.register). Turned-off kinds are listed with enabled false.",
    "params": [],
    "example": {
      "name": "The bundled kinds",
      "argv": [
        "kinds",
        "list"
      ]
    }
  },
  {
    "namespace": "kinds",
    "verb": "get",
    "method": "kinds.get",
    "summary": "One track kind.",
    "params": [
      {
        "name": "kind",
        "flag": "kind",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The kind's id."
      }
    ],
    "example": {
      "name": "The audio kind",
      "argv": [
        "kinds",
        "get",
        "audio"
      ]
    }
  },
  {
    "namespace": "kinds",
    "verb": "register",
    "method": "kinds.register",
    "summary": "Offer a track kind, or replace one with the same id while this connection is open.",
    "description": "Only for a new sort of content or a new way to edit it (a motor axis, a lighting fixture, clips with their own editor). A kind that holds what a bundled kind holds and opens the same editor is refused with error 1004 and a message saying what it is instead: a sound that shapes audio is an audio effect, a sound played by notes is an instrument and something that changes notes is a MIDI effect; each is a Faust or WebAssembly module that loads on any track (slots.set, midifx.add). docs/EXTENDING.md has the whole decision guide. Goes away when this connection closes; tracks already made from it stay, with everything they hold. A kind with an id that is taken (even audio or midi) covers it until then. Slot files must be absolute paths and follow slots.set's rules; a kind folder (~/.signalbox/kinds) is the way to ship files with a kind.",
    "params": [
      {
        "name": "kind",
        "flag": "kind",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The kind, as in a package's signalbox-kind.json."
      }
    ],
    "example": {
      "name": "Offer a motor axis track",
      "argv": [
        "kinds",
        "register",
        "{\"id\":\"org.example.axis\",\"name\":\"Motor axis\",\"holds\":[\"signal\"],\"signal\":{\"type\":\"\",\"port\":\"\",\"loop\":0,\"lanes\":[{\"id\":\"position\",\"name\":\"Position\",\"max\":1,\"address\":\"/axis/position\"}]},\"colour\":\"#0d9488\"}"
      ]
    }
  },
  {
    "namespace": "kinds",
    "verb": "unregister",
    "method": "kinds.unregister",
    "summary": "Take back a track kind this connection registered.",
    "params": [
      {
        "name": "kind",
        "flag": "kind",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The kind's id."
      }
    ],
    "example": {
      "name": "Take back the motor axis kind",
      "argv": [
        "kinds",
        "unregister",
        "org.example.axis"
      ]
    }
  },
  {
    "namespace": "kinds",
    "verb": "set-enabled",
    "method": "kinds.setEnabled",
    "summary": "Turn a track kind on or off, and remember the choice.",
    "description": "A kind that is off is not offered by Add track or tracks.add. Tracks that already use it keep working. Bundled kinds can be turned off too.",
    "params": [
      {
        "name": "kind",
        "flag": "kind",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The kind's id."
      },
      {
        "name": "enabled",
        "flag": "enabled",
        "required": true,
        "positional": true,
        "type": "boolean",
        "description": "True to offer it."
      }
    ],
    "example": {
      "name": "Turn off signal tracks",
      "argv": [
        "kinds",
        "set-enabled",
        "signal",
        "false"
      ]
    }
  },
  {
    "namespace": "kinds",
    "verb": "reload",
    "method": "kinds.reload",
    "summary": "Read the kinds folder again (~/.signalbox/kinds), after adding, changing or removing a package.",
    "description": "Packages that could not be read, and packages that are not a track kind at all (a bundled kind with an effect or instrument loaded), are listed in errors with what to do instead.",
    "localOnly": true,
    "params": [],
    "example": {
      "name": "Nothing in the folder yet",
      "argv": [
        "kinds",
        "reload"
      ]
    }
  },
  {
    "namespace": "library",
    "verb": "list",
    "method": "library.list",
    "summary": "List everything installed on this computer: extensions, track kinds, signal track types, sound modules, themes and layouts.",
    "description": "One list for Settings > Extensions, with what each item adds, where it came from, whether it is on and what can be done with it. Extensions come first, then the rest; things an extension registered (track types, outputs, themes) appear both under the extension's adds and as items of their own with from set.",
    "localOnly": true,
    "params": [
      {
        "name": "type",
        "flag": "type",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "extension",
          "kind",
          "signal-type",
          "module",
          "theme",
          "layout"
        ],
        "description": "Only items of this type."
      }
    ],
    "example": {
      "name": "The track kinds",
      "argv": [
        "library",
        "list",
        "--type",
        "kind"
      ]
    }
  },
  {
    "namespace": "library",
    "verb": "set-enabled",
    "method": "library.setEnabled",
    "summary": "Turn an extension, track kind or sound module on or off, and remember the choice.",
    "description": "Extensions start or stop; kinds and modules stop being offered in menus. Tracks and slots that already use them keep working. Things an extension registered go with the extension: turn the extension off instead. Turning an extension on or off, or restarting it, sends extensions.changed instead.",
    "localOnly": true,
    "params": [
      {
        "name": "item",
        "flag": "item",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The item's id from library.list."
      },
      {
        "name": "enabled",
        "flag": "enabled",
        "required": true,
        "positional": true,
        "type": "boolean",
        "description": "True to turn it on."
      }
    ],
    "example": {
      "name": "Turn off the signal track kind",
      "argv": [
        "library",
        "set-enabled",
        "kind:signal",
        "false"
      ]
    }
  },
  {
    "namespace": "library",
    "verb": "reload",
    "method": "library.reload",
    "summary": "Read an item's files again: restart an extension, or read the kinds folder again.",
    "description": "Without item, reads the user's folders again (track kinds; themes, layouts and modules are read again on every look anyway). Turning an extension on or off, or restarting it, sends extensions.changed instead.",
    "localOnly": true,
    "params": [
      {
        "name": "item",
        "flag": "item",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The item's id from library.list; leave out for every folder."
      }
    ],
    "example": {
      "name": "Read every folder again",
      "argv": [
        "library",
        "reload"
      ]
    }
  },
  {
    "namespace": "library",
    "verb": "remove",
    "method": "library.remove",
    "summary": "Remove something installed: forget an extension, or move a theme, layout, kind package or module out of the user's folders.",
    "description": "Extensions are stopped and forgotten; their folder stays. Kind packages and module files move to ~/.signalbox/removed (movedTo says where), so they can be put back. Built-in items and things an extension registered can't be removed; turn them or the extension off instead.",
    "localOnly": true,
    "params": [
      {
        "name": "item",
        "flag": "item",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The item's id from library.list."
      }
    ]
  },
  {
    "namespace": "performance",
    "verb": "get",
    "method": "performance.get",
    "summary": "Read the CPU load, late audio callbacks and dropouts, overall and per track.",
    "description": "Find what is heavy before it clicks: each track's share of the audio callback, the worst moment since the last reset, and how many callbacks ran late. Poll it once or twice a second for a meter, or wait for performance.dropout.",
    "params": [],
    "example": {
      "name": "Read the load",
      "argv": [
        "performance",
        "get"
      ]
    }
  },
  {
    "namespace": "performance",
    "verb": "reset",
    "method": "performance.reset",
    "summary": "Start the peaks and the late and dropout counts again.",
    "params": [],
    "example": {
      "name": "Start counting again",
      "argv": [
        "performance",
        "reset"
      ]
    }
  },
  {
    "namespace": "samples",
    "verb": "roots",
    "method": "samples.roots",
    "summary": "List the library folders and how the scan is going.",
    "description": "Library folders are the user's sample folders; everything under them is indexed in the background.",
    "params": [],
    "example": {
      "name": "A new library",
      "argv": [
        "samples",
        "roots"
      ]
    }
  },
  {
    "namespace": "samples",
    "verb": "add-root",
    "method": "samples.addRoot",
    "summary": "Add a sample folder to the library and scan it.",
    "description": "Scanning runs in the background (samples.changed reports progress). A folder inside one already in the library is refused; a parent of folders in the library takes their place.",
    "localOnly": true,
    "params": [
      {
        "name": "path",
        "flag": "path",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The folder."
      }
    ],
    "example": {
      "name": "Add a folder",
      "argv": [
        "samples",
        "add-root",
        "{repo}/tests/references"
      ]
    }
  },
  {
    "namespace": "samples",
    "verb": "remove-root",
    "method": "samples.removeRoot",
    "summary": "Take a folder out of the library.",
    "description": "Its samples leave the index; tags and favorites are kept and come back if the folder is added again. No files are touched.",
    "localOnly": true,
    "params": [
      {
        "name": "path",
        "flag": "path",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The folder, as samples.roots lists it."
      }
    ]
  },
  {
    "namespace": "samples",
    "verb": "scan",
    "method": "samples.scan",
    "summary": "Look for new, changed and deleted files in the library folders.",
    "description": "Returns at once; only new or changed files are analysed again.",
    "params": [
      {
        "name": "path",
        "flag": "path",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "One library folder; left out, all of them."
      }
    ],
    "example": {
      "name": "Nothing to scan",
      "argv": [
        "samples",
        "scan"
      ]
    }
  },
  {
    "namespace": "samples",
    "verb": "sources",
    "method": "samples.sources",
    "summary": "Folders where sample apps keep their downloads, found on this computer or not.",
    "description": "Today this knows where Splice puts sounds (its desktop app and plugin, and its Ableton Live integration). Add one with samples.addRoot: files are indexed where they are, and each pack shows up as a collection.",
    "params": [],
    "example": {
      "name": "What is known",
      "argv": [
        "samples",
        "sources"
      ]
    }
  },
  {
    "namespace": "samples",
    "verb": "add-remote",
    "method": "samples.addRemote",
    "summary": "List samples that are kept somewhere else and not on this computer yet.",
    "description": "For extensions that mirror the library to a store (see extensions/library-sync). Each sample is listed and searched like any other, marked away, until samples.fetch brings its file to path. Paths that already have a file, or are in the library from a scan, are left alone. Called by an extension, the samples belong to it; otherwise to provider.",
    "params": [
      {
        "name": "samples",
        "flag": "samples",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "Up to 2000 per call."
      },
      {
        "name": "provider",
        "flag": "provider",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Who fetches them, when the caller is not an extension."
      }
    ],
    "example": {
      "name": "One kick that is still in the store",
      "argv": [
        "samples",
        "add-remote",
        "[{\"path\":\"{tmp}/cloud/kick.wav\",\"bytes\":88244,\"seconds\":0.5,\"sampleRate\":44100,\"channels\":2,\"type\":\"one-shot\",\"category\":\"kick\"}]",
        "--provider",
        "org.example.store"
      ]
    }
  },
  {
    "namespace": "samples",
    "verb": "remove-remote",
    "method": "samples.removeRemote",
    "summary": "Forget away samples.",
    "description": "Only samples that are still away, and only the caller's own (an extension's, or provider's). Files that have arrived stay.",
    "params": [
      {
        "name": "paths",
        "flag": "paths",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Which; left out, all of them."
      },
      {
        "name": "provider",
        "flag": "provider",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Whose, when the caller is not an extension."
      }
    ],
    "example": {
      "name": "Forget everything from one store",
      "argv": [
        "samples",
        "remove-remote",
        "--provider",
        "org.example.store"
      ]
    }
  },
  {
    "namespace": "samples",
    "verb": "fetch",
    "method": "samples.fetch",
    "summary": "Ask for an away sample's file.",
    "description": "Returns at once. Whoever listed the sample hears samples.fetchRequested, downloads the file to its path and calls samples.arrived; samples.changed follows and the sample is no longer away.",
    "params": [
      {
        "name": "path",
        "flag": "path",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "An away sample."
      }
    ],
    "example": {
      "name": "Fetch the kick",
      "argv": [
        "samples",
        "fetch",
        "{tmp}/cloud/kick.wav"
      ]
    }
  },
  {
    "namespace": "samples",
    "verb": "arrived",
    "method": "samples.arrived",
    "summary": "Say that a file is now at its path (or could not be fetched).",
    "description": "The file is analysed at once and becomes an ordinary sample; a preview that was waiting for it starts. With error, the sample stays away and shows the reason. Also takes in any new sample file without waiting for a scan.",
    "params": [
      {
        "name": "path",
        "flag": "path",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The file."
      },
      {
        "name": "error",
        "flag": "error",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Why the fetch failed, in words for a person."
      }
    ]
  },
  {
    "namespace": "samples",
    "verb": "search",
    "method": "samples.search",
    "summary": "Find samples by words, type, tempo, key, tags and more.",
    "description": "Every word must appear in the name, folders, category, tags, collections or key; a word starting with - must not. With a tempo range, samples without a tempo are left out.",
    "params": [
      {
        "name": "text",
        "flag": "text",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Words to look for."
      },
      {
        "name": "type",
        "flag": "type",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "loop",
          "one-shot",
          ""
        ],
        "description": "Only loops or only one-shots."
      },
      {
        "name": "category",
        "flag": "category",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Only this category (see Sample.category)."
      },
      {
        "name": "bpmMin",
        "flag": "bpm-min",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Slowest tempo."
      },
      {
        "name": "bpmMax",
        "flag": "bpm-max",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Fastest tempo."
      },
      {
        "name": "key",
        "flag": "key",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Only this key (C, F#m, Bb minor ...)."
      },
      {
        "name": "keyRelative",
        "flag": "key-relative",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Also the relative major or minor (Am with C)."
      },
      {
        "name": "favorites",
        "flag": "favorites",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Only favorites."
      },
      {
        "name": "tag",
        "flag": "tag",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Only samples with this tag."
      },
      {
        "name": "collection",
        "flag": "collection",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Only samples in this collection."
      },
      {
        "name": "root",
        "flag": "root",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Only under this library folder."
      },
      {
        "name": "where",
        "flag": "where",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "here",
          "away"
        ],
        "description": "here: only files on this computer; away: only samples not downloaded yet. Left out, both."
      },
      {
        "name": "maxSeconds",
        "flag": "max-seconds",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Only samples this short or shorter."
      },
      {
        "name": "sort",
        "flag": "sort",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "name",
          "bpm",
          "key",
          "length",
          "recent",
          "added"
        ],
        "description": "Order: name (default), bpm, key, length, recent (last used first), added (newest file first)."
      },
      {
        "name": "offset",
        "flag": "offset",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "Skip this many (paging)."
      },
      {
        "name": "limit",
        "flag": "limit",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "At most this many (default 100)."
      }
    ],
    "example": {
      "name": "An empty library",
      "argv": [
        "samples",
        "search",
        "--text",
        "kick",
        "--type",
        "one-shot"
      ]
    }
  },
  {
    "namespace": "samples",
    "verb": "get",
    "method": "samples.get",
    "summary": "One sample's details.",
    "params": [
      {
        "name": "path",
        "flag": "path",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The file."
      }
    ]
  },
  {
    "namespace": "samples",
    "verb": "update",
    "method": "samples.update",
    "summary": "Favorite, tag or file a sample, or correct its tempo, key, type or category.",
    "description": "Only the fields given change. tags and collections replace the lists. null puts tempo, key, type or category back to what analysis found. A file outside the library can be tagged from this computer too; it is analysed on the spot.",
    "params": [
      {
        "name": "path",
        "flag": "path",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The file."
      },
      {
        "name": "favorite",
        "flag": "favorite",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Star it."
      },
      {
        "name": "tags",
        "flag": "tags",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Its tags, all of them."
      },
      {
        "name": "collections",
        "flag": "collections",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "The collections it is in, all of them."
      },
      {
        "name": "bpm",
        "flag": "bpm",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Its tempo; 0 for none; null: back to the detected one."
      },
      {
        "name": "key",
        "flag": "key",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Its key; empty for none; null: back to the detected one."
      },
      {
        "name": "type",
        "flag": "type",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Loop or one-shot; null: back to the detected one."
      },
      {
        "name": "category",
        "flag": "category",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Its category; null: back to the detected one."
      }
    ]
  },
  {
    "namespace": "samples",
    "verb": "facets",
    "method": "samples.facets",
    "summary": "What the library holds: counts by category, key, tag and collection.",
    "description": "Useful for filter menus.",
    "params": [],
    "example": {
      "name": "An empty library",
      "argv": [
        "samples",
        "facets"
      ]
    }
  },
  {
    "namespace": "samples",
    "verb": "rename-collection",
    "method": "samples.renameCollection",
    "summary": "Rename a collection, or remove it (empty name) from every sample.",
    "params": [
      {
        "name": "from",
        "flag": "from",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The collection."
      },
      {
        "name": "to",
        "flag": "to",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "Its new name; empty removes it."
      }
    ],
    "example": {
      "name": "No such collection",
      "argv": [
        "samples",
        "rename-collection",
        "Old",
        "New"
      ]
    }
  },
  {
    "namespace": "samples",
    "verb": "preview",
    "method": "samples.preview",
    "summary": "Audition a sample on the main outputs, transport running or not.",
    "description": "Starting another sample replaces the one playing. With sync, a sample with a tempo is stretched to the project tempo (pitch kept) and, when the transport runs, starts in time with the beat. An away sample is fetched first (fetching is true in the reply) and plays when it arrives.",
    "localOnly": true,
    "params": [
      {
        "name": "path",
        "flag": "path",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "Any audio file on this computer."
      },
      {
        "name": "sync",
        "flag": "sync",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Follow the project tempo."
      },
      {
        "name": "loop",
        "flag": "loop",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Repeat until stopped."
      },
      {
        "name": "gain",
        "flag": "gain",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Level, default 0.7."
      },
      {
        "name": "start",
        "flag": "start",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Start this many seconds in."
      }
    ]
  },
  {
    "namespace": "samples",
    "verb": "stop-preview",
    "method": "samples.stopPreview",
    "summary": "Stop auditioning.",
    "params": [],
    "example": {
      "name": "Stop",
      "argv": [
        "samples",
        "stop-preview"
      ]
    }
  },
  {
    "namespace": "samples",
    "verb": "preview-state",
    "method": "samples.previewState",
    "summary": "What is being auditioned, and where it is.",
    "params": [],
    "example": {
      "name": "Nothing playing",
      "argv": [
        "samples",
        "preview-state"
      ]
    }
  },
  {
    "namespace": "samples",
    "verb": "missing",
    "method": "samples.missing",
    "summary": "Audio files the open project uses that can't be found, with library files of the same name.",
    "description": "Clips whose file is missing play silence until relinked; saving keeps the path they expect.",
    "params": [],
    "example": {
      "name": "Nothing missing",
      "argv": [
        "samples",
        "missing"
      ]
    }
  },
  {
    "namespace": "samples",
    "verb": "relink",
    "method": "samples.relink",
    "summary": "Point every clip that uses a missing (or any) file at another WAV file.",
    "description": "Each clip keeps where it starts and which part of the source it plays. Undoable.",
    "localOnly": true,
    "params": [
      {
        "name": "from",
        "flag": "from",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The file the clips use now."
      },
      {
        "name": "to",
        "flag": "to",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The WAV file to use instead."
      }
    ]
  },
  {
    "namespace": "samples",
    "verb": "relink-found",
    "method": "samples.relinkFound",
    "summary": "Relink every missing file that the library has a likely match for.",
    "description": "A match is a library file with the same name (the same size wins). Undoable, one step per file. Each relinked track sends track.changed.",
    "params": [],
    "example": {
      "name": "Nothing missing",
      "argv": [
        "samples",
        "relink-found"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "set-midi-output",
    "method": "tracks.setMidiOutput",
    "summary": "Send a track's MIDI to an external synth or another program.",
    "description": "The track's notes and controllers (from its clips and the live input it monitors) go to the named MIDI output as well as to its instrument, sample-accurate within each audio block. Empty its instrument slot to hear only the external synth. A note-off goes out only for a note that was sent, and changing or clearing the output ends notes left sounding on the old one. The host opens the output by name; when no output has that name nothing is sent. One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "device",
        "flag": "device",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The MIDI output's name, or null to stop sending."
      },
      {
        "name": "channel",
        "flag": "channel",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "1-16 to put everything on one channel; 0 (the default) keeps each message's own."
      }
    ],
    "example": {
      "name": "Play the bells on an external synth, channel 2",
      "argv": [
        "tracks",
        "set-midi-output",
        "bells",
        "IAC Driver Bus 1",
        "--channel",
        "2"
      ]
    }
  },
  {
    "namespace": "tracks",
    "verb": "play-note",
    "method": "tracks.playNote",
    "summary": "Play a note into a track now, as a keyboard would: for screen keyboards, phones, panels and agents.",
    "description": "The note goes to the track's MIDI effects and instrument at once, whether or not the track is armed. Velocity 0 releases it, so send one call to press and one to let go. While the transport is recording on an armed track the note goes into the take; otherwise it is remembered and clips.capture can make a clip of it afterwards. For pads of a drum rack by pad number, see drums.hit.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "note",
        "flag": "note",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "MIDI note number; 60 is middle C."
      },
      {
        "name": "velocity",
        "flag": "velocity",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "How hard, 0 to 1. 0 releases the note. Default 0.8."
      },
      {
        "name": "channel",
        "flag": "channel",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "MIDI channel, 1 to 16. Default 1."
      }
    ],
    "example": {
      "name": "Press middle C",
      "argv": [
        "tracks",
        "play-note",
        "bells",
        "60",
        "--velocity",
        "0.9"
      ]
    }
  },
  {
    "namespace": "racks",
    "verb": "get",
    "method": "racks.get",
    "summary": "Read the rack in a slot: its chains, devices, zones and macros.",
    "description": "Load a new rack with slots.set kind \"rack\" (name \"audio\" or \"instrument\"), or wrap what a slot holds with racks.group. Its knobs are ordinary parameters of the slot: see mixer.parameters.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track or group."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot that holds the rack."
      }
    ],
    "example": {
      "name": "Read a new audio rack",
      "argv": [
        "racks",
        "get",
        "drums",
        "1"
      ]
    }
  },
  {
    "namespace": "racks",
    "verb": "set",
    "method": "racks.set",
    "summary": "Change a rack: add or remove chains and devices, set zones, map macros, add modulators.",
    "description": "Send the whole rack back with your changes. Devices whose id and source stay the same keep running (with their sound and settings); new ones load now, removed ones stop. Give new chains, devices and modulators new ids (c, d and m followed by a number, see nextId). A macro moves each mapped device parameter from min (macro at 0) to max (macro at 1). One undo step. Modulators move macros by themselves; their settings are parameters (see Rack).",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track or group."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot that holds the rack."
      },
      {
        "name": "rack",
        "flag": "rack",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "The rack as racks.get gives it (errors and now are ignored)."
      }
    ],
    "example": {
      "name": "A dry chain and a wet chain picked by the chain selector",
      "argv": [
        "racks",
        "set",
        "drums",
        "1",
        "{\"type\":\"audio\",\"chains\":[{\"id\":\"c1\",\"name\":\"Dry\",\"devices\":[]},{\"id\":\"c2\",\"name\":\"Wet\",\"select\":[64,127],\"devices\":[]}],\"macros\":[{\"name\":\"Space\"}]}"
      ]
    }
  },
  {
    "namespace": "racks",
    "verb": "group",
    "method": "racks.group",
    "summary": "Put what a slot holds into a new rack, as its first chain.",
    "description": "The device keeps its settings, parameter values, automation and controls (their targets move from param:SLOT:ID to param:SLOT:dN.ID). An instrument slot becomes an instrument rack, an effect an audio rack. One undo step.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track or group."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The slot that holds the rack."
      }
    ],
    "example": {
      "name": "Wrap the synth in an instrument rack",
      "argv": [
        "racks",
        "group",
        "drums",
        "0"
      ]
    }
  },
  {
    "namespace": "racks",
    "verb": "presets",
    "method": "racks.presets",
    "summary": "List the rack presets that come with Signalbox.",
    "description": "Ready-made racks with their macros named and mapped: audio effect racks Space (an echo into a reverb), Glue (a compressor and an EQ for a group or the mix), Crunch (an amp into a bit crusher), Low end (a compressor into a bass enhancer for a bass part), Room (a short reverb for a piano or a guitar) and Wide beside dry (the sound as it is beside a chorused copy), and instrument racks Piano and strings (two layers), Bass under keys (an upright bass below middle C, an electric piano above) and Choir and bells (two layers). Each has its `name`, a `description` of what the macros do, its `type` and the whole `rack`. To load one, make a rack with `slots.set` (kind `rack`, name `audio` or `instrument` to match the `type`) and send the preset's `rack` to `racks.set`; the macros are then the slot's parameters `macro1`, `macro2` and so on (`mixer.parameters`). In the app they are at the top of the rack presets in the slot menus, above the ones saved with Save rack as preset. A preset whose devices are not installed is left out of the list.",
    "params": [
      {
        "name": "type",
        "flag": "type",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "audio",
          "instrument"
        ],
        "description": "Only presets of this type. Default: both."
      }
    ],
    "example": {
      "name": "The audio racks",
      "argv": [
        "racks",
        "presets",
        "--type",
        "audio"
      ]
    }
  },
  {
    "namespace": "midifx",
    "verb": "list",
    "method": "midifx.list",
    "summary": "The MIDI effects on a track, in the order notes meet them.",
    "description": "MIDI effects sit in front of the instrument and change notes as they pass: clip notes, live playing and the track's pattern alike. What comes out of the last one is what the instrument, the inserts and the track's MIDI output get. Recordings keep what was played in, before the effects.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      }
    ],
    "example": {
      "name": "The bells start with none",
      "argv": [
        "midifx",
        "list",
        "bells"
      ]
    }
  },
  {
    "namespace": "midifx",
    "verb": "add",
    "method": "midifx.add",
    "summary": "Add a MIDI effect to a track: an arpeggiator, a chord, a scale, a Wasm MIDI effect or a plugin's MIDI effect.",
    "description": "Built-ins load at once; modules and plugins load in the background (loading is true until they are ready; track.changed says when). Something that is not a MIDI effect stays in its place with an error and passes notes through. Use midifx.catalog for what is installed.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "index",
        "flag": "index",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "Where in the chain, from 0; leave it out to add at the end."
      },
      {
        "name": "kind",
        "flag": "kind",
        "required": true,
        "positional": true,
        "type": "string",
        "enum": [
          "builtin",
          "wasm",
          "plugin"
        ],
        "description": "What to load: \"builtin\" (arpeggiator, chord, scale or note-length), \"wasm\" (a WebAssembly module whose meta says \"midiEffect\": true, see docs/WASM.md) or \"plugin\" (an AU MIDI FX or a VST3 that plays MIDI, desktop app only)."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Built-in effect name, or a display name for a WebAssembly module."
      },
      {
        "name": "code",
        "flag": "code",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The module's bytes in base64, for kind wasm."
      },
      {
        "name": "path",
        "flag": "path",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "A .wasm file on this computer. Reloaded when the file changes. Only from programs on this computer."
      },
      {
        "name": "pluginId",
        "flag": "plugin-id",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded."
      },
      {
        "name": "sandbox",
        "flag": "sandbox",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "For plugins: run it in its own process (see slots.set)."
      }
    ],
    "example": {
      "name": "Arpeggiate the bells",
      "argv": [
        "midifx",
        "add",
        "bells",
        "builtin",
        "--name",
        "arpeggiator"
      ]
    }
  },
  {
    "namespace": "midifx",
    "verb": "set",
    "method": "midifx.set",
    "summary": "Replace the MIDI effect in one place of a track's chain.",
    "description": "Keeps its place and bypass; parameter values start again from the new effect's defaults.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "index",
        "flag": "index",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The effect's place in the chain, from 0."
      },
      {
        "name": "kind",
        "flag": "kind",
        "required": true,
        "positional": true,
        "type": "string",
        "enum": [
          "builtin",
          "wasm",
          "plugin"
        ],
        "description": "What to load: \"builtin\" (arpeggiator, chord, scale or note-length), \"wasm\" (a WebAssembly module whose meta says \"midiEffect\": true, see docs/WASM.md) or \"plugin\" (an AU MIDI FX or a VST3 that plays MIDI, desktop app only)."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "Built-in effect name, or a display name for a WebAssembly module."
      },
      {
        "name": "code",
        "flag": "code",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The module's bytes in base64, for kind wasm."
      },
      {
        "name": "path",
        "flag": "path",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "A .wasm file on this computer. Reloaded when the file changes. Only from programs on this computer."
      },
      {
        "name": "pluginId",
        "flag": "plugin-id",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded."
      },
      {
        "name": "sandbox",
        "flag": "sandbox",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "For plugins: run it in its own process (see slots.set)."
      }
    ],
    "example": {
      "name": "Swap the arpeggiator for a chord",
      "argv": [
        "midifx",
        "set",
        "bells",
        "0",
        "builtin",
        "--name",
        "chord"
      ]
    }
  },
  {
    "namespace": "midifx",
    "verb": "remove",
    "method": "midifx.remove",
    "summary": "Take a MIDI effect out of a track's chain.",
    "description": "Notes it was playing stop.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "index",
        "flag": "index",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The effect's place in the chain, from 0."
      }
    ],
    "example": {
      "name": "Remove the arpeggiator",
      "argv": [
        "midifx",
        "remove",
        "bells",
        "0"
      ]
    }
  },
  {
    "namespace": "midifx",
    "verb": "move",
    "method": "midifx.move",
    "summary": "Move a MIDI effect to another place in the chain.",
    "description": "The effects between shift over. Order matters: a scale before an arpeggiator corrects the held notes, after it corrects each step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "from",
        "flag": "from",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "Its place now."
      },
      {
        "name": "to",
        "flag": "to",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "Its new place."
      }
    ],
    "example": {
      "name": "Put the chord first",
      "argv": [
        "midifx",
        "move",
        "bells",
        "1",
        "0"
      ]
    }
  },
  {
    "namespace": "midifx",
    "verb": "set-bypass",
    "method": "midifx.setBypass",
    "summary": "Turn a MIDI effect off (notes pass through) or back on.",
    "description": "Safe during a show. Notes it was playing stop when it changes.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "index",
        "flag": "index",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The effect's place in the chain, from 0."
      },
      {
        "name": "bypass",
        "flag": "bypass",
        "required": true,
        "positional": true,
        "type": "boolean",
        "description": "True passes notes through untouched."
      }
    ],
    "example": {
      "name": "Bypass the arpeggiator",
      "argv": [
        "midifx",
        "set-bypass",
        "bells",
        "0",
        "true"
      ]
    }
  },
  {
    "namespace": "midifx",
    "verb": "set-parameter",
    "method": "midifx.setParameter",
    "summary": "Set a parameter of a MIDI effect.",
    "description": "The value is clamped to the parameter's range (list parameters round to a whole number) and kept with the project. Safe during a show.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "index",
        "flag": "index",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The effect's place in the chain, from 0."
      },
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The parameter's id, from midifx.list."
      },
      {
        "name": "value",
        "flag": "value",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "The new value, in the parameter's range."
      }
    ],
    "example": {
      "name": "Arpeggiate in eighths",
      "argv": [
        "midifx",
        "set-parameter",
        "bells",
        "0",
        "rate",
        "1"
      ]
    }
  },
  {
    "namespace": "midifx",
    "verb": "presets",
    "method": "midifx.presets",
    "summary": "List the presets of a MIDI effect.",
    "description": "Presets are named sets of parameter values. A WebAssembly MIDI effect brings its own in a NAME.presets.json file beside it, the built-in effects (arpeggiator, chord, scale, note-length) come with theirs, and people save more with midifx.savePreset. A plugin has none here, and canSave is false for it. Sorted by name; a saved preset hides an effect's own preset of the same name. `current` marks the preset the effect's parameters sit on.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "index",
        "flag": "index",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The effect's place in the chain, from 0."
      }
    ]
  },
  {
    "namespace": "midifx",
    "verb": "apply-preset",
    "method": "midifx.applyPreset",
    "summary": "Set a MIDI effect's parameters to a preset.",
    "description": "Every parameter the preset names goes to its value and the others go back to how they start, in one undo step. A value for a parameter the effect does not have is skipped; `set` counts the ones that were set.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "index",
        "flag": "index",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The effect's place in the chain, from 0."
      },
      {
        "name": "name",
        "flag": "name",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The preset's name, from midifx.presets."
      }
    ]
  },
  {
    "namespace": "midifx",
    "verb": "save-preset",
    "method": "midifx.savePreset",
    "summary": "Save a MIDI effect's parameter values as a preset.",
    "description": "Writes the current value of every parameter to a file in the presets folder of this computer (~/.signalbox/presets/midi-effects/EFFECT/NAME.json), where every project finds it. Saving under a name that exists replaces that preset; an effect's own presets are never changed, a saved one of the same name is shown instead. The name is also the file's name, so it cannot hold / \\ : * ? \" < > |. Plugins keep their own presets and cannot be saved here.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "index",
        "flag": "index",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The effect's place in the chain, from 0."
      },
      {
        "name": "name",
        "flag": "name",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "What to call the preset."
      }
    ]
  },
  {
    "namespace": "midifx",
    "verb": "remove-preset",
    "method": "midifx.removePreset",
    "summary": "Remove a MIDI effect preset someone saved.",
    "description": "Moves the preset's file to ~/.signalbox/removed, so a slip can be undone by moving it back. Presets that came with an effect stay; if a saved preset was hiding one of those, the effect's own shows again.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "index",
        "flag": "index",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The effect's place in the chain, from 0."
      },
      {
        "name": "name",
        "flag": "name",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The preset's name, from midifx.presets."
      }
    ]
  },
  {
    "namespace": "midifx",
    "verb": "catalog",
    "method": "midifx.catalog",
    "summary": "What can go in a MIDI-effect chain on this computer.",
    "description": "The built-in effects, then the WebAssembly MIDI effects that are turned on in Settings > Extensions (from the modules folders and from extensions such as the MIDI effects pack). Plugins are listed by the desktop app's plugin browser.",
    "params": [],
    "example": {
      "name": "The built-in arpeggiator comes first",
      "argv": [
        "midifx",
        "catalog"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "set-automation-mode",
    "method": "mixer.setAutomationMode",
    "summary": "Choose how a strip uses its automation: off, read, touch, latch or write.",
    "description": "Recordings in progress on the strip end where they are. Undoable.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a group id or \"master\"."
      },
      {
        "name": "mode",
        "flag": "mode",
        "required": true,
        "positional": true,
        "type": "string",
        "enum": [
          "off",
          "read",
          "touch",
          "latch",
          "write"
        ],
        "description": "The mode."
      }
    ],
    "example": {
      "name": "Record the bells' fader by touch",
      "argv": [
        "mixer",
        "set-automation-mode",
        "bells",
        "touch"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "reenable-automation",
    "method": "mixer.reenableAutomation",
    "summary": "Let lanes overridden by hand play again.",
    "description": "One lane (strip and target), every lane of a strip (strip only) or every lane of every strip (no params).",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "A track id, a group id or \"master\". Leave out for every strip."
      },
      {
        "name": "target",
        "flag": "target",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "One lane's target. Leave out for every lane of the strip."
      }
    ],
    "example": {
      "name": "Hand the bells' fader back to its lane",
      "argv": [
        "mixer",
        "reenable-automation"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "touch-control",
    "method": "mixer.touchControl",
    "summary": "Hold or let go of a control, for touch and latch recording.",
    "description": "A surface with touch-sensitive faders calls this when a fader is grabbed (down true) and released (false). Without it a control counts as held while it keeps moving and as let go after half a second without a change.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a group id or \"master\"."
      },
      {
        "name": "target",
        "flag": "target",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The control's target."
      },
      {
        "name": "down",
        "flag": "down",
        "required": true,
        "positional": true,
        "type": "boolean",
        "description": "True when grabbed, false when let go."
      }
    ],
    "example": {
      "name": "Grab the bells' fader",
      "argv": [
        "mixer",
        "touch-control",
        "bells",
        "gain",
        "true"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "shift-automation",
    "method": "mixer.shiftAutomation",
    "summary": "Move or copy every lane's points in a range of a strip.",
    "description": "Points from `from` up to `to` (quarters on the strip's clock) move by `delta` quarters, replacing what was at the destination; with copy true the originals stay. Lanes with no point in the range are left alone. One undo step. clips.move and clips.duplicate do this themselves when automationFollowsClips is on.",
    "params": [
      {
        "name": "strip",
        "flag": "strip",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "A track id, a group id or \"master\"."
      },
      {
        "name": "from",
        "flag": "from",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Start of the range, in quarters."
      },
      {
        "name": "to",
        "flag": "to",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "End of the range, in quarters (after from)."
      },
      {
        "name": "delta",
        "flag": "delta",
        "required": true,
        "positional": true,
        "type": "number",
        "description": "Quarters to move by (negative: earlier)."
      },
      {
        "name": "copy",
        "flag": "copy",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "True to keep the originals. Default false."
      }
    ],
    "example": {
      "name": "Move the bells' automation in the first bar a bar later",
      "argv": [
        "mixer",
        "shift-automation",
        "bells",
        "0",
        "4",
        "4"
      ]
    }
  },
  {
    "namespace": "mixer",
    "verb": "set-automation-follows-clips",
    "method": "mixer.setAutomationFollowsClips",
    "summary": "Choose whether moving or duplicating a clip takes the automation under it along.",
    "description": "Saved with the project. On by default.",
    "params": [
      {
        "name": "on",
        "flag": "on",
        "required": true,
        "positional": true,
        "type": "boolean",
        "description": "True to move automation with clips."
      }
    ],
    "example": {
      "name": "Keep automation where it is when clips move",
      "argv": [
        "mixer",
        "set-automation-follows-clips",
        "false"
      ]
    }
  },
  {
    "namespace": "transport",
    "verb": "set-quantize",
    "method": "transport.setQuantize",
    "summary": "Set launch quantize: when locates, Stop and cue jumps happen while playing.",
    "description": "Saved with the project. See LaunchQuantize.",
    "params": [
      {
        "name": "quantize",
        "flag": "quantize",
        "required": true,
        "positional": true,
        "type": "string",
        "enum": [
          "none",
          "1/4",
          "1/2",
          "1bar",
          "2bars",
          "4bars",
          "8bars"
        ],
        "description": "none, 1/4, 1/2, 1bar, 2bars, 4bars or 8bars."
      }
    ],
    "example": {
      "name": "Jumps wait for the next bar",
      "argv": [
        "transport",
        "set-quantize",
        "1bar"
      ]
    }
  },
  {
    "namespace": "cues",
    "verb": "list",
    "method": "cues.list",
    "summary": "The cue list, in play order, and where the playhead is in it.",
    "params": [],
    "example": {
      "name": "No cues yet",
      "argv": [
        "cues",
        "list"
      ]
    }
  },
  {
    "namespace": "cues",
    "verb": "add",
    "method": "cues.add",
    "summary": "Add another cue for a marker (to play its section again).",
    "description": "Undoable. Every marker already has a cue of its own (adding a marker adds it), so this adds a repeat. It ends at the next marker in time unless given an end, and goes on to the next cue unless given another follow action.",
    "params": [
      {
        "name": "marker",
        "flag": "marker",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The marker it starts at."
      },
      {
        "name": "index",
        "flag": "index",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "Where in the list (0 is first); left out to add it at the end."
      },
      {
        "name": "follow",
        "flag": "follow",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "next",
          "stop",
          "wait",
          "loop"
        ],
        "description": "What happens at its end."
      },
      {
        "name": "wait",
        "flag": "wait",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Seconds before the next cue plays, for follow wait (up to an hour)."
      },
      {
        "name": "end",
        "flag": "end",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "The marker it ends at; null or left out for the next marker in time."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Its own name; null or left out to use the marker's."
      },
      {
        "name": "skip",
        "flag": "skip",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Skip it: it stays in the list, but Go and follow actions pass over it."
      },
      {
        "name": "loopFrom",
        "flag": "loop-from",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "For follow loop: the first bar to vamp, counted from 1 (the bar its marker is in) on the first clock. Give loopTo with it; null or 0 with loopTo null or 0 loops the whole cue."
      },
      {
        "name": "loopTo",
        "flag": "loop-to",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "For follow loop: the last bar to vamp, included; at or after loopFrom."
      }
    ],
    "example": {
      "name": "Cue the verse",
      "argv": [
        "cues",
        "add",
        "m1"
      ]
    }
  },
  {
    "namespace": "cues",
    "verb": "update",
    "method": "cues.update",
    "summary": "Change a cue's marker, end, name, follow action, wait or skip.",
    "description": "Undoable. Only the fields given change. A marker left with no cue gets a fresh one, after the cue of the marker before it in time.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The cue."
      },
      {
        "name": "marker",
        "flag": "marker",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "The marker it starts at."
      },
      {
        "name": "follow",
        "flag": "follow",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "next",
          "stop",
          "wait",
          "loop"
        ],
        "description": "What happens at its end."
      },
      {
        "name": "wait",
        "flag": "wait",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "Seconds before the next cue plays, for follow wait (up to an hour)."
      },
      {
        "name": "end",
        "flag": "end",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "The marker it ends at; null or left out for the next marker in time."
      },
      {
        "name": "name",
        "flag": "name",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "Its own name; null or left out to use the marker's."
      },
      {
        "name": "skip",
        "flag": "skip",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Skip it: it stays in the list, but Go and follow actions pass over it."
      },
      {
        "name": "loopFrom",
        "flag": "loop-from",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "For follow loop: the first bar to vamp, counted from 1 (the bar its marker is in) on the first clock. Give loopTo with it; null or 0 with loopTo null or 0 loops the whole cue."
      },
      {
        "name": "loopTo",
        "flag": "loop-to",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "For follow loop: the last bar to vamp, included; at or after loopFrom."
      }
    ],
    "example": {
      "name": "Stop after the verse, wait 4 seconds, then play on",
      "argv": [
        "cues",
        "update",
        "q1",
        "--follow",
        "wait",
        "--wait",
        "4"
      ]
    }
  },
  {
    "namespace": "cues",
    "verb": "remove",
    "method": "cues.remove",
    "summary": "Remove a cue (its marker stays).",
    "description": "Undoable. Removing a marker's last cue removes the marker too, since a marker and its cue are one thing; use skip to leave a section out without removing it.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The cue."
      }
    ],
    "example": {
      "name": "Remove a cue",
      "argv": [
        "cues",
        "remove",
        "q1"
      ]
    }
  },
  {
    "namespace": "cues",
    "verb": "move",
    "method": "cues.move",
    "summary": "Move a cue to another place in the play order.",
    "description": "Undoable.",
    "params": [
      {
        "name": "id",
        "flag": "id",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The cue."
      },
      {
        "name": "index",
        "flag": "index",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "Its new place (0 is first)."
      }
    ],
    "example": {
      "name": "Play the chorus first",
      "argv": [
        "cues",
        "move",
        "q2",
        "0"
      ]
    }
  },
  {
    "namespace": "cues",
    "verb": "from-markers",
    "method": "cues.fromMarkers",
    "summary": "Put the cue list in timeline order.",
    "description": "Undoable. One cue per marker in time order, each keeping the follow action, wait and skip of that marker's first cue; repeats are dropped.",
    "params": [],
    "example": {
      "name": "Cue every marker",
      "argv": [
        "cues",
        "from-markers"
      ]
    }
  },
  {
    "namespace": "cues",
    "verb": "get",
    "method": "cues.get",
    "summary": "Where the playhead is in the cue list.",
    "params": [],
    "example": {
      "name": "Outside every cue",
      "argv": [
        "cues",
        "get"
      ]
    }
  },
  {
    "namespace": "cues",
    "verb": "go",
    "method": "cues.go",
    "summary": "Go: the one button for playing a cue list.",
    "description": "Stopped, it plays the current cue (or the first). While a wait counts down, it plays the next cue now. While playing, it queues the next cue for the end of this one, which also ends a loop and skips a stop.",
    "params": [],
    "example": {
      "name": "Go from the top",
      "argv": [
        "cues",
        "go"
      ]
    }
  },
  {
    "namespace": "cues",
    "verb": "jump",
    "method": "cues.jump",
    "summary": "Go to a cue: now, at the next bar, or at the end of the cue playing.",
    "description": "While stopped it goes there at once, and plays if play is true (otherwise it stands ready there for Go). A queued jump can be dropped with cues.cancel.",
    "params": [
      {
        "name": "cue",
        "flag": "cue",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The cue."
      },
      {
        "name": "when",
        "flag": "when",
        "required": false,
        "positional": false,
        "type": "string",
        "enum": [
          "now",
          "bar",
          "end"
        ],
        "description": "now (the default), bar (the next bar line of the first clock) or end (of the cue playing)."
      },
      {
        "name": "play",
        "flag": "play",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Start playing when stopped (default true)."
      }
    ],
    "example": {
      "name": "Stand ready at the chorus",
      "argv": [
        "cues",
        "jump",
        "q2",
        "--play",
        "false"
      ]
    }
  },
  {
    "namespace": "cues",
    "verb": "cancel",
    "method": "cues.cancel",
    "summary": "Drop a queued jump and stop a wait from playing.",
    "params": [],
    "example": {
      "name": "Nothing to cancel",
      "argv": [
        "cues",
        "cancel"
      ]
    }
  },
  {
    "namespace": "drums",
    "verb": "get",
    "method": "drums.get",
    "summary": "A drum rack's kit: its pads, what each plays, how it sounds and what it is doing.",
    "description": "Drum machine tracks hold a drum rack with synthesized drums, drum rack tracks one with pads for samples; any track can hold one (slots.set kind drums). Each pad has a note, a name, a colour, a source and its sound values. light, hits and playing say what it is doing now, for pad controller lights.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "The slot holding the drum rack; leave out for the track's first."
      }
    ],
    "example": {
      "name": "The kick is pad 0, bottom-left",
      "argv": [
        "drums",
        "get",
        "bells"
      ]
    }
  },
  {
    "namespace": "drums",
    "verb": "set",
    "method": "drums.set",
    "summary": "Give a drum rack a whole kit: a built-in kit, a folder of samples or a kit of your own.",
    "description": "Give one of preset (a kit from drums.catalog), folder (a folder of WAV files: one per pad, by the note in its name such as \"36 kick.wav\", else in name order) or kit (pads as drums.get gives them). A drum rack already in the slot stays loaded, so sounds ringing go on; with none there, one is put in. Sound values set by hand stay unless reset is true (presets and folders always start fresh). One undo step.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "The slot holding the drum rack; leave out for the track's first."
      },
      {
        "name": "preset",
        "flag": "preset",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "A built-in kit's id."
      },
      {
        "name": "folder",
        "flag": "folder",
        "required": false,
        "positional": false,
        "type": "string",
        "description": "A folder of WAV files on this computer (local only)."
      },
      {
        "name": "kit",
        "flag": "kit",
        "required": false,
        "positional": false,
        "type": "json",
        "description": "The kit: name, banks (1-8), volume and pads."
      },
      {
        "name": "reset",
        "flag": "reset",
        "required": false,
        "positional": false,
        "type": "boolean",
        "description": "Drop sound values set by hand, so the kit's own play."
      }
    ],
    "example": {
      "name": "Load the punchy kit",
      "argv": [
        "drums",
        "set",
        "bells",
        "--preset",
        "punch"
      ]
    }
  },
  {
    "namespace": "drums",
    "verb": "set-pad",
    "method": "drums.setPad",
    "summary": "Change one pad: what it plays, its note, name, colour, choke group or sound.",
    "description": "Leave out what stays. Sound values (tune ... start) are the slot's parameters, so they change like mixer.setParameter (and stop automation of them from playing until re-enabled, as any hand move does). Giving a source of sample with a path, or of synth with a model, starts the pad from that voice's own sound unless sound values are given too. A path is local only. effects replaces the pad's own effect chain; each effect passes the same checks as slots.set.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "The slot holding the drum rack; leave out for the track's first."
      },
      {
        "name": "pad",
        "flag": "pad",
        "required": true,
        "positional": true,
        "type": "integer",
        "description": "The pad's index from 0."
      },
      {
        "name": "change",
        "flag": "change",
        "required": true,
        "positional": true,
        "type": "json",
        "description": "What to change."
      }
    ],
    "example": {
      "name": "Rename the clap and put it in choke group 2",
      "argv": [
        "drums",
        "set-pad",
        "bells",
        "3",
        "{\"name\":\"Big clap\",\"choke\":2}"
      ]
    }
  },
  {
    "namespace": "drums",
    "verb": "hit",
    "method": "drums.hit",
    "summary": "Play a pad now, as if it was struck: for pad controllers, phones and panels.",
    "description": "Give pad (its index) or note. Velocity 0 releases a gate pad. Hits play at once and are not recorded; to record, send notes to the track's MIDI input instead.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "pad",
        "flag": "pad",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "The pad's index from 0."
      },
      {
        "name": "velocity",
        "flag": "velocity",
        "required": false,
        "positional": false,
        "type": "number",
        "description": "How hard, 0 to 1 (default 0.8); 0 releases."
      },
      {
        "name": "note",
        "flag": "note",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "Play the pad on this note instead of naming the pad."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "The slot holding the drum rack; leave out for the track's first."
      }
    ],
    "example": {
      "name": "Hit the snare",
      "argv": [
        "drums",
        "hit",
        "bells",
        "--pad",
        "2",
        "--velocity",
        "1"
      ]
    }
  },
  {
    "namespace": "drums",
    "verb": "lights",
    "method": "drums.lights",
    "summary": "What every pad of a drum rack is doing, small enough to poll for controller lights.",
    "description": "The same as drums.pads events, for one rack, on demand.",
    "params": [
      {
        "name": "track",
        "flag": "track",
        "required": true,
        "positional": true,
        "type": "string",
        "description": "The track's id."
      },
      {
        "name": "slot",
        "flag": "slot",
        "required": false,
        "positional": false,
        "type": "integer",
        "description": "The slot holding the drum rack; leave out for the track's first."
      }
    ],
    "example": {
      "name": "All ready",
      "argv": [
        "drums",
        "lights",
        "bells"
      ]
    }
  },
  {
    "namespace": "drums",
    "verb": "catalog",
    "method": "drums.catalog",
    "summary": "The drum voices, characters and built-in kits a drum rack offers.",
    "description": "Voices are synthesized: each has a General MIDI note it starts on and a colour.",
    "params": [],
    "example": {
      "name": "Kick first",
      "argv": [
        "drums",
        "catalog"
      ]
    }
  }
];

/** Every event, for `signalbox watch`. */
export const events = [
  {
    "name": "transport.changed",
    "summary": "The transport started, stopped, started or stopped recording, moved, or its loop changed."
  },
  {
    "name": "clocks.tick",
    "summary": "Where every clock is now. About 20 times a second while playing, and once on stop."
  },
  {
    "name": "clocks.changed",
    "summary": "A clock's tempo, meter or link changed, from the API or the app."
  },
  {
    "name": "tracks.changed",
    "summary": "Tracks were added, removed or reordered."
  },
  {
    "name": "track.changed",
    "summary": "A track's settings changed, from the API or the app."
  },
  {
    "name": "clips.changed",
    "summary": "A track's clips changed."
  },
  {
    "name": "slot.changed",
    "summary": "A slot finished loading, was emptied, or was bypassed for CPU."
  },
  {
    "name": "mixer.changed",
    "summary": "A group, a strip's routing, automation or controls, or a parameter changed, from the API or the app. When the mix outputs change, strip is \"mix\"."
  },
  {
    "name": "export.progress",
    "summary": "An export started, moved on (about 10 times a second), finished, failed or was cancelled."
  },
  {
    "name": "tracks.listening",
    "summary": "A listen for levels (`tracks.levelByListening`) started or ended; when it ended, `tracks` says what was heard and where each fader went."
  },
  {
    "name": "project.changed",
    "summary": "A project was opened, created or saved, or got unsaved changes."
  },
  {
    "name": "recording.finished",
    "summary": "A recording pass ended and its clips are on their tracks."
  },
  {
    "name": "session.error",
    "summary": "Something failed in the background, such as a slot that could not load."
  },
  {
    "name": "extensions.changed",
    "summary": "An extension was installed, removed, started, stopped, crashed or restarted."
  },
  {
    "name": "extensions.log",
    "summary": "A line an extension printed (stdout or stderr), or a note from Signalbox about it (host)."
  },
  {
    "name": "ports.frame",
    "summary": "What an output port should show at atMs: every lane routed to it and the cues since the last frame. Sent only to the connection that registered the port, without subscribing."
  },
  {
    "name": "show.changed",
    "summary": "Show-safe was turned on or off, or the preloaded project changed or finished loading."
  },
  {
    "name": "bus.message",
    "summary": "A message someone sent with bus.post."
  },
  {
    "name": "theme.changed",
    "summary": "The theme in use changed: switched, or its file was edited. Also sent when themes were added or removed."
  },
  {
    "name": "layout.changed",
    "summary": "The window layout in use changed: switched, saved, removed, or rearranged by the user."
  },
  {
    "name": "markers.changed",
    "summary": "Markers were added, removed, renamed or moved, from the API, the app or an undo."
  },
  {
    "name": "performance.dropout",
    "summary": "The audio ran late or the device dropped out. Sent at most once a second while it keeps happening."
  },
  {
    "name": "samples.changed",
    "summary": "The sample library changed: a scan made progress or finished, or a sample was tagged, starred or corrected. At most a few times a second."
  },
  {
    "name": "samples.fetchRequested",
    "summary": "Someone asked for an away sample (samples.fetch, or a preview of it). The extension named in provider downloads the file to path and calls samples.arrived."
  },
  {
    "name": "cues.changed",
    "summary": "The cue list changed: a cue was added, removed, moved or changed, or a marker it uses moved."
  },
  {
    "name": "cues.state",
    "summary": "The current cue, a queued jump or a wait changed: a cue started, stopped, or is counting down."
  },
  {
    "name": "drums.pads",
    "summary": "Pads of a drum rack started or stopped sounding: for lights on pad controllers. Sent at most about 20 times a second, only to subscribers."
  }
];
