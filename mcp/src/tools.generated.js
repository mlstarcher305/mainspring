// Generated from api/signalbox.openrpc.json by tools/apigen (gen-mcp.mjs). Do not edit: change the schema and run npm run generate.
// SPDX-License-Identifier: MIT

/** The API version these tools were generated for. */
export const API_VERSION = "0.1.0";

/** One MCP tool per API method: name, API method, description, input schema, annotations. */
export const tools = [
  {
    "name": "session_hello",
    "method": "session.hello",
    "description": "Identify the server and list what it can do.\n\nCall this first. It reports the app and API versions, the engine's sample rate, and optional capabilities such as 'faust' (live-coded Faust modules).\n\nExample (Say hello): {\"client\":\"my-script\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "client": {
          "type": "string",
          "maxLength": 80,
          "description": "A short name for your program, shown in Signalbox's log."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "transport_play",
    "method": "transport.play",
    "description": "Start playback.\n\nStarts every clock from its current position. Calling it while already playing does nothing.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "transport_stop",
    "method": "transport.stop",
    "description": "Stop playback and return to the start.\n\nStops the transport (and recording), silences held notes and moves every clock back to quarter 0.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "transport_get",
    "method": "transport.get",
    "description": "Read the transport state.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "transport_record",
    "method": "transport.record",
    "description": "Start or stop recording.\n\nRecording starts playback if it is stopped. Each armed track gets a new clip when recording stops; recording.finished reports it.\n\nExample (Record): {\"on\":true}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "on": {
          "type": "boolean",
          "description": "True to record into every armed track, false to stop recording and keep playing."
        }
      },
      "required": [
        "on"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "transport_locate",
    "method": "transport.locate",
    "description": "Move the playhead.\n\nEvery clock jumps to where it would be at that moment. Works while playing or stopped. While playing with launch quantize on, it waits for the next grid line (see transport.setQuantize).\n\nExample (Go to 2 seconds): {\"seconds\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "seconds": {
          "type": "number",
          "minimum": 0,
          "description": "Where to go, in seconds from the start of the timeline."
        }
      },
      "required": [
        "seconds"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "transport_setLoop",
    "method": "transport.setLoop",
    "description": "Turn the loop on or off and set its range.\n\nCan fail with: 1004 Invalid value.\n\nExample (Loop the first 4 seconds): {\"enabled\":true,\"startSeconds\":0,\"endSeconds\":4}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "enabled": {
          "type": "boolean",
          "description": "True to loop."
        },
        "startSeconds": {
          "type": "number",
          "minimum": 0,
          "description": "Loop start in seconds. Defaults to the current loop start."
        },
        "endSeconds": {
          "type": "number",
          "minimum": 0,
          "description": "Loop end in seconds; must be after the start. Defaults to the current loop end."
        }
      },
      "required": [
        "enabled"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "transport_setPunch",
    "method": "transport.setPunch",
    "description": "Turn punch in/out on or off and set its range.\n\nWith punch on, transport.record only records between inSeconds and outSeconds. Pressed before the punch-in point, Record plays and drops into record there on the exact sample (TransportState.recordWaiting is true until then); at the punch-out point recording ends and playback carries on. Pressed past the punch-out point, Record records as if punch were off. Saved with the project. Undoable.\n\nCan fail with: 1004 Invalid value.\n\nExample (Record only bars 3 and 4 (at 120 BPM)): {\"enabled\":true,\"inSeconds\":4,\"outSeconds\":8}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "enabled": {
          "type": "boolean",
          "description": "True to punch."
        },
        "inSeconds": {
          "type": "number",
          "minimum": 0,
          "description": "Where recording starts, in seconds. Defaults to the current punch-in point."
        },
        "outSeconds": {
          "type": "number",
          "minimum": 0,
          "description": "Where recording ends, in seconds; must be after inSeconds. Defaults to the current punch-out point."
        }
      },
      "required": [
        "enabled"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "transport_setCountIn",
    "method": "transport.setCountIn",
    "description": "Set how many bars are counted in before recording.\n\nWhen Record is pressed while stopped, the engine first clicks this many bars of the first clock, at the tempo and meter under the playhead, while the playhead stands still; recording then starts on the sample the last bar ends. TransportState.recordWaiting is true and countInLeftSeconds counts down meanwhile. Play, Stop or record off during the count cancels it. No count-in happens when Record is pressed while already playing. Saved with the project.\n\nCan fail with: 1004 Invalid value.\n\nExample (Count one bar in): {\"bars\":1}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "bars": {
          "type": "integer",
          "minimum": 0,
          "maximum": 8,
          "description": "Bars to count, 0 to 8; 0 turns the count-in off."
        }
      },
      "required": [
        "bars"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "transport_setMetronome",
    "method": "transport.setMetronome",
    "description": "Turn the metronome on or off, and say where it clicks.\n\nA click on every beat of a clock while playing, higher on the bar line. It is never part of an export, a bounce or a freeze. By default it goes to outputs 1-2 at full level and follows the first clock. `output` sends it (and the count-in) to another pair, such as 3 for outputs 3-4 feeding in-ears, so the audience does not hear it; a pair the audio device does not have stays silent. `levelDb` sets how loud, `clock` which clock it follows. What is left out stays as it was. Saved with the project.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Metronome on): {\"on\":true}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "on": {
          "type": "boolean",
          "description": "True to click."
        },
        "output": {
          "type": "integer",
          "minimum": 1,
          "maximum": 63,
          "description": "The left output of the pair to click on: 1, 3, 5 and so on."
        },
        "levelDb": {
          "type": "number",
          "minimum": -60,
          "maximum": 12,
          "description": "The click's level in dB, -60 to 12. 0 is the usual level."
        },
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock the metronome follows."
        }
      },
      "required": [
        "on"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_list",
    "method": "clocks.list",
    "description": "List every clock with its tempo, meter, link and position.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_get",
    "method": "clocks.get",
    "description": "Read one clock.\n\nCan fail with: 1001 Not found.\n\nExample (Read clock a): {\"clock\":\"a\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        }
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_add",
    "method": "clocks.add",
    "description": "Add a clock.\n\nThe new clock starts at the current position of the timeline. Up to 64 clocks.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1005 Limit reached; 1010 Show-safe mode is on.\n\nExample (Add a 5/4 clock at 100 BPM): {\"bpm\":100,\"numerator\":5,\"denominator\":4,\"id\":\"c\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "bpm": {
          "type": "number",
          "minimum": 1,
          "maximum": 999,
          "description": "Starting tempo. Default 120."
        },
        "numerator": {
          "type": "integer",
          "minimum": 1,
          "maximum": 64,
          "description": "Beats per bar. Default 4."
        },
        "denominator": {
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
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The id you want. If it is taken or left out, Signalbox picks one."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_setTempo",
    "method": "clocks.setTempo",
    "description": "Change a clock's tempo.\n\nThe change applies within one audio block and keeps the clock's position continuous. Setting the tempo of a linked clock unlinks it first. Clocks linked to this one follow the new tempo.\n\nCan fail with: 1001 Not found.\n\nExample (Set clock a to 132 BPM): {\"clock\":\"a\",\"bpm\":132}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "bpm": {
          "type": "number",
          "minimum": 1,
          "maximum": 999,
          "description": "Quarter notes per minute."
        }
      },
      "required": [
        "clock",
        "bpm"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_setMeter",
    "method": "clocks.setMeter",
    "description": "Change a clock's meter.\n\nApplies within one audio block. Metronome tracks on the clock follow the new meter.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Put clock b in 5/8): {\"clock\":\"b\",\"numerator\":5,\"denominator\":8}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "numerator": {
          "type": "integer",
          "minimum": 1,
          "maximum": 64,
          "description": "Beats per bar."
        },
        "denominator": {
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
      },
      "required": [
        "clock",
        "numerator",
        "denominator"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_setKey",
    "method": "clocks.setKey",
    "description": "Set or clear the key of a clock.\n\nA clock's key is the root note and scale of everything that follows it. Scale MIDI effects whose Key is set to Clock move notes into it, and the piano roll shades the notes outside it. It changes no notes by itself, except in pattern clips written in steps of the key (`s1 s3 s5`), which are read again in the new key. Leave out scale to clear the key. It is one undo step and is saved with the project.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Put clock a in D minor): {\"clock\":\"a\",\"root\":2,\"scale\":\"minor\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "root": {
          "type": "integer",
          "minimum": 0,
          "maximum": 11,
          "default": 0,
          "description": "The root note: 0 is C, 1 is C sharp, up to 11 for B. Ignored when the key is cleared."
        },
        "scale": {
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
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_keyChords",
    "method": "clocks.keyChords",
    "description": "List the chords a clock's key offers: one on each step of its scale.\n\nThe chords built in thirds on each step of the key in force on the clock (C major gives C, Dm, Em, F, G, Am, Bdim; with `sevenths`, Cmaj7, Dm7, Em7, Fmaj7, G7, Am7, Bm7b5). Use them to write a progression that fits: `clocks.setChords` or `clocks.writeChords` takes them from here. Only scales of seven notes have them; a step whose stack of thirds is no chord in the list is left out. Changes nothing. Refused when the clock has no key at that place.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (The chords of D minor): {\"clock\":\"a\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "at": {
          "type": "number",
          "minimum": 0,
          "description": "The quarter of the clock whose key is meant, for a clock with key changes. Default 0."
        },
        "sevenths": {
          "type": "boolean",
          "description": "Four-note chords in place of triads. Default false."
        }
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_progressions",
    "method": "clocks.progressions",
    "description": "List stock chord progressions spelled in a clock's key.\n\nThe progressions the chord menu's Write a progression from here offers, in the key of the clock: each as the steps of the scale its chords stand on and as chord text, a bar a chord, ready for `clocks.writeChords` (`C | G | Am | F`). Some have a name (Canon, Twelve-bar blues); the others are known by their chords. A scale without seven notes offers no chords and so no progressions. To make each chord last two bars or half a bar afterwards, use `clocks.paceChords`. Changes nothing.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (In A minor): {\"clock\":\"a\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "at": {
          "type": "number",
          "minimum": 0,
          "description": "The quarter of the clock whose key is meant, for a clock with key changes. Default 0."
        }
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_chordNumerals",
    "method": "clocks.chordNumerals",
    "description": "Read a clock's chords as Roman numerals in its key.\n\nWhat each chord on the chord lane is in the key at its place: G7 in C major is `V7`, A minor `vi`, Bb `bVII`. Numerals say how a progression works whatever key it is in, which is what an agent needs to compare it with another, continue it or explain it. The numeral counts the steps of the key's own scale when it has seven notes (in A minor, C is `III`) and of the major scale otherwise; small letters mean a minor third; `°` is diminished and `ø` half diminished. `inKey` says whether every tone of the chord is a note of the scale. A chord where the clock has no key has `numeral`, `inKey` and `key` null. `text` is the numerals in order, one space apart. Read-only.\n\nCan fail with: 1001 Not found.\n\nExample (Four chords in C major): {\"clock\":\"a\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        }
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_chordChart",
    "method": "clocks.chordChart",
    "description": "Read the song's chords as a chart: sections, bars and bar lines.\n\nThe chord lane written out the way a player reads it. The first line has the key at the start, the tempo and the meter. Then comes each section of the song (the stretch from one marker to the next, as `markers.outline` finds them; what lies before the first marker is called Start) with its name and length, and its bars four to a line between bar lines: `| Dm9 | G13 | Cmaj9 | A7b13 |`. Chords that share a bar stand side by side, and a bar that repeats the single chord of the bar before is written `%`. With `numerals` the chords are written by their place in the key at each chord (`ii9`, `V13`), which reads the same in any key and goes back in through `clocks.writeChords`; a chord where the clock has no key keeps its name. A song without markers or clips is charted as one stretch to the end of its last chord's bar. Refused with 1004 when the clock has no chords. Read-only.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Eight bars in C major): {\"clock\":\"a\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "numerals": {
          "type": "boolean",
          "default": false,
          "description": "Write each chord by its place in the key instead of by name. Default false."
        }
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_writeChart",
    "method": "clocks.writeChart",
    "description": "Write a whole chord chart: rows of chords and the names of the sections.\n\nA song's harmony and form in one text, the way charts are passed around. Each line is a row of chords as `clocks.writeChords` reads them (`| C | % | F G | G7 |`, or without bar lines a bar for each chord; numerals and numbers where the clock has a key at `at`), or the name of the section that starts with the next row. A line is a name when it is not chords, and always when it ends in `:`, stands in `[brackets]` or carries a note in parentheses such as `(8 bars)`, which is how to name a section `A` or `B`. Blank lines are skipped, and so is a first line that tells the tempo, so what `clocks.chordChart` returns can be written back as it is. The chords are written from `at` on as by `clocks.writeChords`, and each named section gets a marker where its first row starts, the same name in the same colour; when the chart names any section, markers that were inside the stretch it covers are replaced. One undo step. Fails with 1004 and changes nothing when the chart has no chords or a word in a row of chords is not a chord.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A verse and a chorus): {\"clock\":\"a\",\"text\":\"Verse\\n| C | % | F G | G7 |\\n\\nChorus\\n| Am | F | C | G |\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "text": {
          "type": "string",
          "minLength": 1,
          "maxLength": 20000,
          "description": "The chart, a row or a section name per line."
        },
        "at": {
          "type": "number",
          "minimum": 0,
          "description": "The quarter of the clock where the first bar starts. Default 0."
        }
      },
      "required": [
        "clock",
        "text"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_setTuning",
    "method": "clocks.setTuning",
    "description": "Set or clear the tuning of a clock.\n\nA clock's tuning says where each key sounds when it is not the usual twelve equal steps to the octave. Every note the clock's tracks play (from clips, from their MIDI effects and from a keyboard played live) then sounds at the nearest key to its tuned pitch, on a MIDI channel of its own with a pitch bend for the rest, the way notes with expression do (MPE): the built-in synth, MPE instruments and MPE hardware play it as written. Clips and MIDI effects keep working with the notes as written; the tuning is applied last, just before the instrument. Give one of `preset` (an id from clocks.tunings), `cents` (the steps of one period above the root, rising, the last one the period: 1200 for an octave) or `scala` (the text of a Scala .scl file). With none of them the clock goes back to twelve equal steps. `a4` is concert pitch, with or without one of those: what the A above middle C sounds at in Hz (432, say), which moves every key by the same amount; left out, it is 440. A tuning with N steps repeats every N keys, so with 19 equal steps an octave is 19 keys. `keys` is a keyboard map for when the keys should not simply take the notes one after another: one entry for each key of a round starting at the root, each the note of the scale that key plays (0 is the root's own) or -1 for a key that stays silent; a seven-note scale on the white keys is [0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6]. It is one undo step and is saved with the project.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Put clock a in quarter tones around A 440): {\"clock\":\"a\",\"preset\":\"24equal\",\"root\":69}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "preset": {
          "type": "string",
          "maxLength": 100,
          "description": "The id of a tuning from clocks.tunings, such as just, meantone, 19equal or bohlen-pierce."
        },
        "cents": {
          "type": "array",
          "minItems": 1,
          "maxItems": 512,
          "items": {
            "type": "number",
            "exclusiveMinimum": 0,
            "maximum": 12000
          },
          "description": "The steps of one period above the root, in cents, rising; the last is the period. [100, 200, ... 1200] is twelve equal steps."
        },
        "scala": {
          "type": "string",
          "maxLength": 65536,
          "description": "The text of a Scala scale file (.scl)."
        },
        "root": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "default": 60,
          "description": "The key that keeps its usual pitch; the tuning is laid out from it in both directions. 60 is middle C, 69 is the A at 440 Hz."
        },
        "a4": {
          "type": "number",
          "minimum": 380,
          "maximum": 480,
          "default": 440,
          "description": "Concert pitch: what the A above middle C sounds at, in Hz. Every key moves with it."
        },
        "kbm": {
          "type": "string",
          "maxLength": 65536,
          "description": "The text of a Scala keyboard mapping (.kbm), to go with the scale: the key it starts on becomes `root`, its reference key and frequency set `a4`, its first and last key become `firstKey` and `lastKey`, and a map that skips or reorders keys becomes `keys` and `keysOctave`."
        },
        "keys": {
          "type": "array",
          "minItems": 1,
          "maxItems": 128,
          "items": {
            "type": "integer",
            "minimum": -1,
            "maximum": 511
          },
          "description": "A keyboard map: for each key of a round starting at `root`, the note of the scale it plays (0 is the root's own note), or -1 for a key that stays silent. After the last entry the map starts again `keysOctave` notes higher. Not together with `kbm`."
        },
        "keysOctave": {
          "type": "integer",
          "minimum": 1,
          "maximum": 512,
          "description": "How many notes of the scale higher each round of `keys` starts. Left out, one period of the scale (12 without a scale)."
        },
        "firstKey": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "default": 0,
          "description": "The lowest key that plays; the keys below it stay silent."
        },
        "lastKey": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "default": 127,
          "description": "The highest key that plays; the keys above it stay silent."
        },
        "name": {
          "type": "string",
          "maxLength": 100,
          "description": "A name to show for `cents`. A preset is shown by its own name and a Scala file by its description."
        }
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_tunings",
    "method": "clocks.tunings",
    "description": "List the tunings that come with Signalbox.\n\nThe presets clocks.setTuning takes by id: just intonation, historical temperaments, equal divisions of the octave and Bohlen-Pierce. Each comes with its steps in cents, so a program can show or change them and send the result as `cents`.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_setKeyChanges",
    "method": "clocks.setKeyChanges",
    "description": "Set the key changes along a clock.\n\nThe key from `clocks.setKey` holds from the clock's start. Each change here takes over from its place on: Scale MIDI effects whose Key is set to Clock follow the key in force at each note. A change with no scale is a stretch with no key. The list replaces the one before and an empty list clears it; two changes at one place keep the later one, and a change that repeats the key before it is dropped. It is one undo step and is saved with the project.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Go up a tone at bar 9 of clock a): {\"clock\":\"a\",\"changes\":[{\"at\":32,\"root\":2,\"scale\":\"major\"}]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "changes": {
          "type": "array",
          "maxItems": 1024,
          "items": {
            "type": "object",
            "description": "A change of key along a clock: from `at` on, this key holds until the next change.",
            "required": [
              "at"
            ],
            "additionalProperties": false,
            "properties": {
              "at": {
                "type": "number",
                "exclusiveMinimum": 0,
                "description": "Where it takes over, in quarters from the clock's start."
              },
              "root": {
                "type": "integer",
                "minimum": 0,
                "maximum": 11,
                "description": "The root note: 0 is C up to 11 for B. Left out when there is no key from here."
              },
              "scale": {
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
                "description": "A scale Signalbox knows by name."
              },
              "name": {
                "type": "string",
                "description": "The key as people say it, such as \"D Major\". In results only."
              }
            }
          },
          "description": "The key changes, in any order."
        }
      },
      "required": [
        "clock",
        "changes"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_setChords",
    "method": "clocks.setChords",
    "description": "Set the chords along a clock.\n\nA clock can carry a chord progression: each chord holds from its quarter until the next one. Scale MIDI effects whose Key is set to Chord move notes onto the tones of the chord playing at that moment, the arrangement shows the chords above the ruler, and programs read them from `state.get` to write parts that fit. The list replaces the one before; an empty list clears it. A chord of type `none` marks a stretch with no chord. It is one undo step and is saved with the project.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Four bars: C, A minor, F major seventh, G seventh): {\"clock\":\"a\",\"chords\":[{\"at\":0,\"root\":0,\"type\":\"maj\"},{\"at\":4,\"root\":9,\"type\":\"min\"},{\"at\":8,\"root\":5,\"type\":\"maj7\"},{\"at\":12,\"root\":7,\"type\":\"7\"}]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "chords": {
          "type": "array",
          "items": {
            "type": "object",
            "required": [
              "at",
              "root",
              "type"
            ],
            "additionalProperties": false,
            "properties": {
              "at": {
                "type": "number",
                "minimum": 0,
                "description": "Where the chord starts, in quarters from the clock's start. It lasts until the next one."
              },
              "root": {
                "type": "integer",
                "minimum": 0,
                "maximum": 11,
                "description": "The root note: 0 is C, 11 is B."
              },
              "type": {
                "type": "string",
                "enum": [
                  "maj",
                  "min",
                  "dim",
                  "aug",
                  "sus2",
                  "sus4",
                  "6",
                  "m6",
                  "7",
                  "maj7",
                  "m7",
                  "m7b5",
                  "dim7",
                  "9",
                  "maj9",
                  "m9",
                  "add9",
                  "7sus4",
                  "11",
                  "m11",
                  "13",
                  "69",
                  "7b9",
                  "7#9",
                  "7#11",
                  "7b13",
                  "7b5",
                  "7#5",
                  "none"
                ],
                "description": "A chord by name. `none` is a stretch with no chord."
              },
              "name": {
                "type": "string",
                "description": "The chord as written on a chart, for example \"F#m7\" or \"C/E\". Given in results; ignored in requests."
              },
              "bass": {
                "type": "integer",
                "minimum": -1,
                "maximum": 11,
                "description": "For a slash chord, the note under the chord when it is not the root: 0 is C, 11 is B (\"C/E\" has 4). It counts as a chord tone. Left out, or -1, for none."
              }
            }
          },
          "maxItems": 4096,
          "description": "Every chord along the clock."
        }
      },
      "required": [
        "clock",
        "chords"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_colourChords",
    "method": "clocks.colourChords",
    "description": "Make a clock's chords plainer or richer: triads, sevenths or ninths.\n\nThe chords that start from `from` up to `to` (all of them when both are left out) become their plain triads, or gain a seventh or a ninth. When the clock has a key at `from` the sevenths and ninths are the key's own: in C major C becomes Cmaj7, G becomes G7, and E minor stays a seventh when ninths are asked for, its ninth lying outside the key. Without a key a major chord gets a major seventh and a minor chord a minor seventh, and a chord that already has a seventh keeps its kind. Suspended and augmented chords and `none` are left alone; a bass note stays. One undo step.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (C G Am F with the sevenths of C major): {\"clock\":\"a\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "colour": {
          "type": "string",
          "enum": [
            "triads",
            "sevenths",
            "ninths"
          ],
          "description": "`triads`, `sevenths` (the default) or `ninths`."
        },
        "from": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "The quarter the change starts at. Default 0."
        },
        "to": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "The quarter it stops before. Default: the end."
        }
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_stepBass",
    "method": "clocks.stepBass",
    "description": "Put thirds and fifths in the bass where that makes the bass line move by step.\n\nAmong the chords that start in the stretch, one whose root leaps from the bass note before it gets its third or its fifth in the bass when that note lies a step (one or two semitones) from the bass note before and from the bass note after: C G Am becomes C G/B Am. Chords that already connect by step, chords that have a bass note of their own, and those no inversion helps are left alone, as are the first and last chord of the lane. With `roots` every bass note in the stretch is taken away instead, so the roots are back in the bass. The parts written from the chords (`clips.fromChords` with a bass part) and the Scale effect follow the bass notes. One undo step; nothing changes and no step is taken when no chord qualifies.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (C G Am F with the bass walking down): {\"clock\":\"a\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "roots": {
          "type": "boolean",
          "description": "True to take the bass notes away instead. Default false."
        },
        "from": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "The quarter the change starts at. Default 0."
        },
        "to": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "The quarter it stops before. Default: the end."
        }
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_fitParts",
    "method": "clocks.fitParts",
    "description": "Fit every part to the clock's chords, after the chords changed.\n\nClips do not follow the chord lane by themselves: change a chord and the parts written earlier still play the old one. This moves the notes of every MIDI clip on the clock's tracks that play notes (drum tracks are left alone) onto the chords as they are now, the way `clips.fitToChords` does for one clip: each note goes to the nearest tone of the chord in force where it starts. With `from` and `to` only clips that overlap that stretch are done. Linked clips are done once. Notes that step between chord tones land on chord tones too, so a melody comes out plainer; a clip that loops is fitted to the chords under its first pass. One undo step, and none when every note already fits.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The bells follow a new chord): {\"clock\":\"b\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock whose chords and tracks are meant."
        },
        "from": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "Only clips that overlap the stretch from here, in quarters of the clock. Default: every clip."
        },
        "to": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "The end of that stretch."
        }
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_paceChords",
    "method": "clocks.paceChords",
    "description": "Spread a clock's chords out or pull them together.\n\nEvery chord after `from` moves so that it lies `factor` times as far from `from`: with 2 each chord lasts twice as long, with 0.5 half as long. Chords at or before `from` stay. Use it for a progression that should change every two bars, or twice a bar. One undo step.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A chord every two bars): {\"clock\":\"a\",\"factor\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "from": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "The quarter the chords are spread from. Default 0."
        },
        "factor": {
          "type": "number",
          "minimum": 0.0625,
          "maximum": 16,
          "description": "How many times as long each chord lasts."
        }
      },
      "required": [
        "clock",
        "factor"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_pushChords",
    "method": "clocks.pushChords",
    "description": "Bring a clock's chord changes in an eighth early, or put them back on the beat.\n\nPushed chords, the way a band anticipates a change: every chord that starts on a whole quarter after `from` and before `to` comes in an eighth early (`by: \"sixteenth\"` for a sixteenth). The chord at `from` itself stays, and so does a chord already off the beat, so calling it twice changes nothing more. Parts written from the chords afterwards (`clips.fromChords`, `clips.partsFromChords`) and the tools that follow the chords take the pushed places. `by: \"none\"` goes the other way: chords in the stretch that are off the beat move to the next whole quarter. One undo step; nothing changes and no step is taken when no chord moves.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Every change an eighth early): {\"clock\":\"a\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "from": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "Chords after this quarter move. Default: every chord but one at the very start."
        },
        "to": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "Chords before this quarter move. Default: to the end."
        },
        "by": {
          "type": "string",
          "enum": [
            "eighth",
            "sixteenth",
            "none"
          ],
          "description": "How early. Default `eighth`."
        }
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_repeatChords",
    "method": "clocks.repeatChords",
    "description": "Write a stretch of a clock's chords again and again after it.\n\nThe chords sounding from `from` up to `to` are written again from `to` on, pass after pass, until `until` (all in quarters), over what was there. The chord sounding at `from` opens each pass, and the chord that sounded at `until` is put back there. Use it to fill a song with a progression written once. Refused when no chord sounds in the stretch. One undo step.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Two bars of C and G fill eight): {\"clock\":\"a\",\"from\":0,\"to\":8,\"until\":16}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "from": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "Where the stretch to repeat starts, in quarters."
        },
        "to": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "Where it ends and the copies start."
        },
        "until": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "Where the copies stop."
        }
      },
      "required": [
        "clock",
        "from",
        "to",
        "until"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_writeChords",
    "method": "clocks.writeChords",
    "description": "Write chords along a clock by name.\n\nChords as people write them: `C Am | Fmaj7 G7`. Bars are separated by `|` and the chords inside a bar share it evenly; without any `|` each chord gets a bar of its own. `%` holds the chord before it and `N.C.` is a stretch with no chord. A chord is a root (a letter, with `#` or `b`) and a type as in ChordType, with the usual other spellings understood (`min`, `-`, `M7`, `+`, `sus`). A slash chord names the note underneath after a `/` (`C/E`, `Dm7/G`). The text starts at `at` and its bars are as long as the clock's meter makes them there. Chords already inside the stretch the text covers are replaced and the rest stay; when chords follow further along, a chord the stretch cuts into picks up again where the text ends (typed past the last chord, the last typed chord holds). Where the clock has a key, a chord may also be written as its place in the key: Roman numerals (`I vi | IV V7`, small letters for minor, `bVII`, `vii°`, `iiø7`) or numbers (`1 6m | 4 5`), read in the key at `at` and stored as the chords they name, so the same line gives the progression in any key. Names and numerals mix freely; a numeral where there is no key fails with 1004. A word that is not a chord fails with 1004 and changes nothing. One undo step.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Four bars typed from the start): {\"clock\":\"a\",\"text\":\"C Am Fmaj7 G7\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "text": {
          "type": "string",
          "minLength": 1,
          "maxLength": 4000,
          "description": "The chords, for example `Dm7 G7 | Cmaj7`, or in a key `ii7 V7 | Imaj7`."
        },
        "at": {
          "type": "number",
          "minimum": 0,
          "description": "The quarter of the clock where the first bar starts. Default 0."
        }
      },
      "required": [
        "clock",
        "text"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_chordsFromClip",
    "method": "clocks.chordsFromClip",
    "description": "Read the chords a MIDI clip plays and write them along its track's clock.\n\nThe reverse of `clips.fromChords`: play or draw the chords, then have them named. A chord is read at each place in the clip where notes start and three or more notes of different names then sound together (starts within an eighth of a quarter count as one place, so a strummed chord is one chord). The lowest note is the root when a chord fits that way, and the bass of a slash chord when it does not; a chord may be played without its fifth, and notes that fit no known chord are passed over. The clip is read as it is heard, loops unrolled. The chords go on the clock the track follows, over the clip's stretch and in place of the chords that were there; chords before and after the clip stay, and a chord that held where the clip ends takes over again there. One undo step. Refused when the clip holds no chords.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (C then A minor, played as block chords): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_chordsFromParts",
    "method": "clocks.chordsFromParts",
    "description": "Write a clock's chords from what its parts play together.\n\nFor a song whose parts were played or drawn before any chord was written. Reads the notes of every pitched part on the clock together (MIDI clips that are not muted, on MIDI tracks without a drum rack, as they are heard with loops unrolled) and writes a chart by the bar: in each bar the chord that covers most of what sounds, so a bass line and a pad two tracks apart make their chord and passing notes or a walking bass do not write chords of their own. A bar gets two chords when its halves plainly differ, and a bar with fewer than three note names keeps the chord before it. The chart is as good as what is played: a voicing without its root is named from the notes that are there. The chords replace those over the bars the parts cover; chords before and after stay. One undo step. With the chords on the lane, every chord tool works on the song: `clips.fromChords`, `clocks.chordNumerals`, `clocks.fitParts`. For the chords of one clip exactly as played, use `clocks.chordsFromClip`.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A bass note and two notes above it make a chord): {\"clock\":\"b\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        }
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_keyFromParts",
    "method": "clocks.keyFromParts",
    "description": "Guess a clock's key from what its parts play together and set it.\n\nThe guess of `clocks.keyFromClip` made from every pitched part on the clock at once (MIDI clips that are not muted, on MIDI tracks without a drum rack, as they are heard with loops unrolled): how long each note name sounds across the parts is weighed against the usual weight of notes in every major and minor key, and the best fit becomes the clock's key, as `clocks.setKey` would set it. One part alone often says too little (a bass line on two notes, a riff on three); together the parts usually name the key. A relative major and minor share their notes, so check the guess by ear and set the other with `clocks.setKey` when it is wrong. One undo step. Refused when the parts hold notes of fewer than three different names. A good first call on a song that came in as MIDI without a key, before `clocks.chordsFromParts` and `clocks.chordNumerals`.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A bass on E and A under a tune on the white keys reads as A minor): {\"clock\":\"a\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        }
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_keyFromChords",
    "method": "clocks.keyFromChords",
    "description": "Guess a clock's key from its chords and set it.\n\nThe guess of `clocks.keyFromParts` made from the chord lane, for a song that has a chart and no notes yet: every chord's tones count for as long as the chord lasts, its root twice and the first and last chord twice again, and the best fit among the major and minor keys becomes the clock's key, as `clocks.setKey` would set it. A relative major and minor share their notes; of those two the one the song opens on wins (a chart that starts on Am reads as A minor, one that starts on C as C major). One undo step. Refused when the chords name fewer than three different notes. `project.fromChart` does this by itself for a chart whose first line gives no key, before the parts are written, so the melody and the review have a key to go by.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Am, F, C and G opening on Am read as A minor): {\"clock\":\"a\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        }
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_keyFromClip",
    "method": "clocks.keyFromClip",
    "description": "Guess the key of a MIDI clip from its notes and make it the key of its track's clock.\n\nWeighs how long each note name sounds in the clip (as it is heard, loops unrolled) against the usual weight of notes in every major and minor key, and sets the best fit as the key of the clock the track follows, as `clocks.setKey` would. A relative major and minor share their notes, so the guess between those two leans on which notes are held longest: check it by ear and set the other with `clocks.setKey` when it is wrong. One undo step. Refused when the clip holds notes of fewer than three different names.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A tune that sits on A, C and E reads as A minor): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_tempoFromClip",
    "method": "clocks.tempoFromClip",
    "description": "Set a clock's tempo so that an audio clip lasts a number of bars.\n\nThe way to start a song from a loop: say how many bars the audio clip is, and the clock its track follows gets the tempo at which that is true (bars of the meter where the clip starts). A clip that follows the tempo is given the new tempo as its source tempo too, so it plays at its own speed and fills the bars exactly. Refused for a clock with tempo changes or a linked clock, and when the tempo would fall outside 20 to 400 BPM. One undo step.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A 1.6 second sample as one bar of 7/8): {\"track\":\"bells\",\"clip\":\"c1\",\"bars\":1}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "bars": {
          "type": "integer",
          "minimum": 1,
          "maximum": 256,
          "description": "How many bars the clip is. Default 1."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_setTempoChanges",
    "method": "clocks.setTempoChanges",
    "description": "Set every tempo along a clock: speed-ups, slow-downs and ramps.\n\nThe list is complete and starts at quarter 0 with the clock's base tempo; send one entry to remove all changes. Clips stay on their quarters, so they move in time with the tempo. A linked clock takes its tempo from its parent, so it is refused until unlinked. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Ramp clock a from 120 to 140 over eight bars): {\"clock\":\"a\",\"tempos\":[{\"at\":0,\"bpm\":120,\"ramp\":true},{\"at\":32,\"bpm\":140}]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "tempos": {
          "type": "array",
          "minItems": 1,
          "maxItems": 1024,
          "items": {
            "type": "object",
            "additionalProperties": false,
            "required": [
              "at",
              "bpm"
            ],
            "description": "A tempo from a quarter on. With ramp, the tempo moves in a straight line (per quarter) to the next change's tempo.",
            "properties": {
              "at": {
                "type": "number",
                "minimum": 0,
                "description": "Quarter on the clock where this tempo starts."
              },
              "bpm": {
                "type": "number",
                "exclusiveMinimum": 0,
                "maximum": 999
              },
              "ramp": {
                "type": "boolean",
                "default": false
              }
            }
          },
          "description": "Every tempo, the first at quarter 0."
        }
      },
      "required": [
        "clock",
        "tempos"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_slowEnding",
    "method": "clocks.slowEnding",
    "description": "Slow the tempo down over the last bars of the song.\n\nA ritardando for the ending: over the last `bars` bars before the end of the clock's last clip the tempo falls in a straight line to `to` percent of what it is where the slowing starts. It is written as two tempo changes (a ramp), to see and edit with `clocks.setTempoChanges`; clips stay on their quarters and take longer to play. It goes well after `clips.addEnding`, so the held chord arrives late and stays. Refused for a linked clock, for a clock nothing plays on, and when the tempo already changes in or after those bars (take those changes out first, which is also how to undo a slowing by hand). Markers are placed in seconds, so one that lies after the start of the slowing no longer sits on its bar. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The last two bars slow to 70 percent): {\"clock\":\"a\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "bars": {
          "type": "integer",
          "minimum": 1,
          "maximum": 8,
          "default": 2,
          "description": "How many bars the slowing takes, counted back from the end of the last clip. Default 2."
        },
        "to": {
          "type": "number",
          "minimum": 30,
          "maximum": 95,
          "default": 70,
          "description": "The tempo at the very end, as a percentage of the tempo where the slowing starts. Default 70."
        }
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_setMeterChanges",
    "method": "clocks.setMeterChanges",
    "description": "Set every meter along a clock, for odd bars and changing time signatures.\n\nThe list is complete and starts at bar 1 with the clock's base meter; send one entry to remove all changes. Metronome tracks and bar numbers follow it. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Clock b in 4/4, with a bar of 7/8 at bar 9): {\"clock\":\"b\",\"meters\":[{\"bar\":1,\"numerator\":4,\"denominator\":4},{\"bar\":9,\"numerator\":7,\"denominator\":8},{\"bar\":10,\"numerator\":4,\"denominator\":4}]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        },
        "meters": {
          "type": "array",
          "minItems": 1,
          "maxItems": 1024,
          "items": {
            "type": "object",
            "additionalProperties": false,
            "required": [
              "bar",
              "numerator",
              "denominator"
            ],
            "description": "A meter from the start of a bar on.",
            "properties": {
              "bar": {
                "type": "integer",
                "minimum": 1,
                "description": "Bar where this meter starts, counted from 1."
              },
              "numerator": {
                "type": "integer",
                "minimum": 1,
                "maximum": 64
              },
              "denominator": {
                "type": "integer",
                "enum": [
                  1,
                  2,
                  4,
                  8,
                  16,
                  32
                ]
              }
            }
          },
          "description": "Every meter, the first at bar 1."
        }
      },
      "required": [
        "clock",
        "meters"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_link",
    "method": "clocks.link",
    "description": "Make a clock follow another clock's tempo at a ratio.\n\nFrom the parent's next bar line, this clock's tempo is the parent's tempo times the ratio, and it stays in a fixed phase with the parent. At that moment this clock jumps forward to its own next bar line so both start a bar together. The result shows the new link straight away; clocks.get and clocks.tick show the new tempo once the link has taken effect.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1002 Invalid link; 1010 Show-safe mode is on.\n\nExample (Lock b to a at 3:4): {\"clock\":\"b\",\"parent\":\"a\",\"ratio\":0.75}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock that will follow."
        },
        "parent": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock to follow. It must not be the same clock or one that already follows this clock."
        },
        "ratio": {
          "type": "number",
          "exclusiveMinimum": 0,
          "maximum": 16,
          "description": "This clock's tempo divided by the parent's tempo, for example 1.5 for 3:2."
        }
      },
      "required": [
        "clock",
        "parent",
        "ratio"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clocks_unlink",
    "method": "clocks.unlink",
    "description": "Stop following another clock.\n\nThe clock keeps its current tempo and position and becomes free. Unlinking a free clock does nothing.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Free clock b): {\"clock\":\"b\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock's id."
        }
      },
      "required": [
        "clock"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_list",
    "method": "tracks.list",
    "description": "List every track in order, without clips and slots.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_get",
    "method": "tracks.get",
    "description": "Read one track, with its clips and slots.\n\nCan fail with: 1001 Not found.\n\nExample (Read the drums): {\"track\":\"drums\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_add",
    "method": "tracks.add",
    "description": "Add a track.\n\nThe new track goes at the end of the list. It can be added while playing. A track starts with what its kind gives it. The instrument is a plugin in slot 0, not part of the kind: a new MIDI track starts with the default instrument (the built-in synth); replace it with slots.set. A signal track starts from a track type (see signals.registerType) or, with no type, with one curve lane called value.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Add a MIDI track on clock b): {\"kind\":\"midi\",\"name\":\"Lead\",\"clock\":\"b\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "kind": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The track kind: audio for recording and playing audio, midi for notes into an instrument, signal for lanes sent to a port, or any installed kind's id. An unknown kind is NotFound; a kind that is turned off is InvalidValue."
        },
        "name": {
          "type": "string",
          "maxLength": 200,
          "description": "A display name. Default \"Audio N\" or \"MIDI N\"."
        },
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock to follow. Default: the first clock."
        },
        "type": {
          "type": "string",
          "description": "For kind signal: the track type to start from."
        }
      },
      "required": [
        "kind"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_duplicate",
    "method": "tracks.duplicate",
    "description": "Copy a track, with its sounds, settings and clips, right below it.\n\nThe copy has the same kind, clock, instrument, effects and MIDI effects with their settings, the same level, pan, output, sends, automation and modulators, and (unless clips is false) copies of the clips, with ids of their own. Linked clips stay linked to the ones they were copied from. It is named after the track with the next free number (\"Bass\" gives \"Bass 2\"), is not armed and not frozen, and takes one undo step. Its sounds load in the background like any slot: watch slots[].loading. MIDI learn and OSC learn mappings are not copied. With `transpose`, the copy is a double of a part: every note in its clips is moved by that many semitones (12 for an octave up), the copied clips are unlinked from the ones they came from so the two tracks can differ, and the track is named for the move (\"Lead +12\"). Only a track that plays notes can be doubled this way, not a drum track or an audio track.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on; 1004 Invalid value.\n\nExample (A second bells track): {\"track\":\"bells\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track to copy."
        },
        "clips": {
          "type": "boolean",
          "description": "False to copy the track without its clips. Default true."
        },
        "transpose": {
          "type": "integer",
          "minimum": -48,
          "maximum": 48,
          "description": "Semitones to move every note of the copy by, to double a part an octave or another interval away. Needs the clips."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_transpose",
    "method": "tracks.transpose",
    "description": "Move every note on a track up or down.\n\nA whole part in another register: every note in the track's MIDI clips moves by `semitones` (-12 for an octave down), in one undo step. The key, the chords and the other tracks stay as they are; to move the whole song use `project.transpose`, and for one clip `clips.transpose`. Linked clips on the track move once and stay linked to each other; a clip linked to one on another track is unlinked first, so the other track does not move. Notes that would leave the MIDI range stay where they are. Only a track that plays notes can be transposed, not a drum track or an audio track, and a track without notes is refused.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The bells an octave down): {\"track\":\"bells\",\"semitones\":-12}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track whose notes to move."
        },
        "semitones": {
          "type": "integer",
          "minimum": -48,
          "maximum": 48,
          "description": "How far, up (positive) or down. 12 is an octave."
        }
      },
      "required": [
        "track",
        "semitones"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_swapClips",
    "method": "tracks.swapClips",
    "description": "Two tracks trade their parts.\n\nEvery clip of one track goes to the other and the other's come back, each in the same place, so the bass line can be heard on the keys or the arpeggio on another instrument without copying anything by hand. Sounds, effects, mix strips and automation stay with their tracks; the clips keep their ids, links and names. Both tracks must follow the same clock and be of one sort (two tracks that play notes, or two drum tracks) and hold MIDI clips only. One undo step; calling it again trades them back.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The drums track's line on a new track): {\"track\":\"drums\",\"with\":\"t3\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "One of the two tracks."
        },
        "with": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The other track."
        }
      },
      "required": [
        "track",
        "with"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_remove",
    "method": "tracks.remove",
    "description": "Remove a track and its clips.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Remove the bells): {\"track\":\"bells\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_removeEmpty",
    "method": "tracks.removeEmpty",
    "description": "Remove every track that has no clip.\n\nTidies up after a template or a sketch: every track with no clip and no recorded take is removed, with its sounds and its mixer strip, in one undo step. Refused when no track is empty, and when every track is (then nothing is on the timeline yet and the tracks are what the project has). Tracks kept empty on purpose, such as a live input or an instrument played by hand, go too, so read `tracks.list` first when in doubt; `project.undo` brings them all back.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_move",
    "method": "tracks.move",
    "description": "Move a track to a new position in the list.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Put the bells first): {\"track\":\"bells\",\"index\":0}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "index": {
          "type": "integer",
          "minimum": 0,
          "description": "The new position, from 0."
        }
      },
      "required": [
        "track",
        "index"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_freeze",
    "method": "tracks.freeze",
    "description": "Freeze a track: play a render of it in place of its instrument and inserts.\n\nRenders the track offline from its start, before its fader and pan, in the background (watch the track's freeze.rendering). When done the track plays the render and its instrument and inserts stop using CPU; its clips and slots are kept, and freeze.stale says when they have changed since. Signal tracks make no audio and cannot be frozen. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Freeze the bells): {\"track\":\"bells\",\"seconds\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "tail": {
          "type": "number",
          "minimum": 0,
          "maximum": 60,
          "description": "Seconds rendered past the end of the last clip, for reverb and release tails. Default 2."
        },
        "seconds": {
          "type": "number",
          "exclusiveMinimum": 0,
          "maximum": 1800,
          "description": "Render this many seconds from the start instead (for a track without clips, such as a drone)."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_bounce",
    "method": "tracks.bounce",
    "description": "Bounce a track in place: render it onto a new audio track and mute this one.\n\nRenders like tracks.freeze, then adds an audio track right after this one holding the render, with this track's fader, pan and output, and mutes this track. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Bounce the bells): {\"track\":\"bells\",\"seconds\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "tail": {
          "type": "number",
          "minimum": 0,
          "maximum": 60,
          "description": "Seconds rendered past the end of the last clip, for reverb and release tails. Default 2."
        },
        "seconds": {
          "type": "number",
          "exclusiveMinimum": 0,
          "maximum": 1800,
          "description": "Render this many seconds from the start instead (for a track without clips, such as a drone)."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_bounceRange",
    "method": "tracks.bounceRange",
    "description": "Bounce part of a track in place: a time range or some clips, rendered to audio.\n\nRenders the track as it sounds (instrument, MIDI effects and inserts, before the fader) over a time range, or over the extent of the named clips with only those clips playing, in the background like tracks.bounce. When done, in one undo step: the render goes on a new audio track after this one (same fader, pan and output), or on this track, rendered without its inserts since it then plays through them; and the source inside the range is cut out at the range's edges and muted (default), kept, or deleted. On the same track muted source moves to a lane of its own, like an old take.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Bounce the bells' first two seconds): {\"track\":\"bells\",\"from\":0,\"to\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "from": {
          "type": "number",
          "minimum": 0,
          "description": "Range start in seconds from the start of the timeline. With `to`; leave both out to use the clips' extent."
        },
        "to": {
          "type": "number",
          "minimum": 0,
          "description": "Range end in seconds."
        },
        "clips": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A clip's id, unique within the project."
          },
          "maxItems": 4096,
          "description": "Only these clips play in the render and are muted, kept or deleted after it. Default: every clip."
        },
        "target": {
          "enum": [
            "new",
            "same"
          ],
          "default": "new",
          "description": "Where the render goes: a new audio track (`new`) or this track (`same`)."
        },
        "source": {
          "enum": [
            "mute",
            "keep",
            "delete"
          ],
          "default": "mute",
          "description": "What happens to the source inside the range. `keep` is refused with target `same`, which would play it twice."
        },
        "tail": {
          "type": "number",
          "minimum": 0,
          "maximum": 60,
          "description": "Seconds rendered past the range, for reverb and release tails. Default 0."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_unfreeze",
    "method": "tracks.unfreeze",
    "description": "Unfreeze a track, or stop a freeze or bounce that is rendering.\n\nThe track plays its own clips through its instrument and inserts again. The render's file stays in the project's audio folder, so undo can bring it back. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Unfreeze the bells): {\"track\":\"bells\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_update",
    "method": "tracks.update",
    "description": "Change a track's settings.\n\nOnly the settings you pass change.\n\nCan fail with: 1001 Not found.\n\nExample (Mute the bells): {\"track\":\"bells\",\"muted\":true}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "name": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "Display name."
        },
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock to follow."
        },
        "gain": {
          "type": "number",
          "minimum": 0,
          "maximum": 4,
          "description": "Linear gain, 1 for unity."
        },
        "pan": {
          "type": "number",
          "minimum": -1,
          "maximum": 1,
          "description": "-1 for left, 0 for centre, 1 for right."
        },
        "muted": {
          "type": "boolean",
          "description": "True to silence the track."
        },
        "solo": {
          "type": "boolean",
          "description": "True to solo the track."
        },
        "armed": {
          "type": "boolean",
          "description": "True to record into this track when recording starts."
        },
        "monitor": {
          "type": "string",
          "enum": [
            "off",
            "auto",
            "on"
          ],
          "description": "When to hear the track's input: off, auto (while armed) or on."
        },
        "player": {
          "type": "string",
          "enum": [
            "stretch",
            "varispeed"
          ],
          "description": "How the track plays audio clips that follow the tempo: stretch (pitch kept) or varispeed (pitch follows speed, like tape)."
        },
        "swing": {
          "type": "number",
          "minimum": 0,
          "maximum": 0.75,
          "description": "Swing on the track's MIDI clips: every second step of swingGrid plays late. 0 is straight, 0.333 puts the late step on the triplet, 0.75 is the most."
        },
        "swingGrid": {
          "type": "number",
          "enum": [
            0.5,
            0.25
          ],
          "description": "The step swing works on, in quarters: 0.5 (eighths, the default) or 0.25 (sixteenths)."
        },
        "mpeBendRange": {
          "type": "integer",
          "minimum": 1,
          "maximum": 96,
          "description": "MPE: how many semitones a full pitch bend is on the channels of notes with their own expression (2 to 16). 48 is the MPE default; set it to what the instrument or controller uses. The track tells the instrument (RPN 0 on those channels) when it changes and when play starts."
        },
        "colour": {
          "type": "integer",
          "minimum": -1,
          "maximum": 5,
          "description": "The track's own colour: 0 to 5, one of the theme's six, or -1 to go back to its kind's colour. Tints the track's bar and its clips."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_spreadPans",
    "method": "tracks.spreadPans",
    "description": "Pan the tracks apart for a first stereo picture.\n\nA sketch with every part in the middle sounds crowded. This puts the tracks named (every track when `tracks` is left out) left and right turn about, the first ones nearest the middle (with an odd number the first stays in it) and the last at `width`, and brings the parts that belong in the middle back to it: drum tracks, the bass (a track named for one, or a MIDI track whose notes lie low), and tracks named Kick, Snare, Lead, Vox, Vocal or Voice. Signal tracks are passed over. It sets each track's `pan`, as `tracks.update` does, in one undo step, and returns the tracks whose pan changed; an empty list means they were already there. It is a starting point to adjust by ear, not a mix.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Two keyboards either side of the drums): {\"width\":0.5}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "tracks": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track's id, such as \"drums\"."
          },
          "maxItems": 256,
          "description": "The tracks to place. Default: every track."
        },
        "width": {
          "type": "number",
          "minimum": 0.1,
          "maximum": 1,
          "default": 0.6,
          "description": "How far out the outermost tracks go: 1 is hard left and right. Default 0.6."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_instrumentsByName",
    "method": "tracks.instrumentsByName",
    "description": "Give each track that still plays the default instrument one that fits its name\n\nLooks at the name of every track that holds MIDI and still plays the instrument a new track starts with (or has an empty instrument slot), and loads an installed instrument that fits it: Bass gets the bass guitar, Upright bass the upright, Piano the piano, Keys or Rhodes the electric piano, Organ, Guitar, Strings or Pad, Cello, Flute, Sax, Brass or Horns, Choir, Lead or Melody, Bells, Marimba or Vibes and so on; a track named after any installed instrument gets that one, and one named Drums, Kit or Beat gets the Drum Machine. Whole words count, in any case. Only instruments this build can load are picked. Tracks whose instrument somebody already chose are left alone unless `replace` is true; tracks whose name says nothing are left alone always. One undo step (\"Instruments by name\"), none when nothing changes. Useful after importing a MIDI file, or before `project.fromChart` on tracks just added and named.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (A track named Drums gets the Drum Machine): {\"tracks\":[\"t3\"]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "tracks": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track's id, such as \"drums\"."
          },
          "maxItems": 256,
          "description": "The tracks to look at. Default: every track."
        },
        "replace": {
          "type": "boolean",
          "default": false,
          "description": "Also change tracks whose instrument is not the default one."
        },
        "apply": {
          "type": "boolean",
          "default": true,
          "description": "False only looks: the result lists what would be chosen and nothing changes."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_effectsByName",
    "method": "tracks.effectsByName",
    "description": "Give each track without effects a first effect chain that fits its name\n\nLooks at the name of every track that holds MIDI and has no effect after its instrument yet, and loads one of the rack presets that come with Signalbox (`racks.presets`) into the slot after the instrument: a track named Drums, Kit or Beat gets Glue (a compressor and an EQ), Lead, Melody, Solo, Vocal, Flute, Sax, Bells or Kalimba gets Space (an echo into a reverb), Pad, Strings, Choir, Organ, Keys or Synth gets Wide beside dry (a chorused copy with its own reverb beside the sound), Electric guitar or Lead guitar gets Crunch, Bass or Sub gets Low end (a compressor into a bass enhancer), and Piano, Guitar, Acoustic or Harp gets Room (a short reverb). The first of these that fits wins, so a bass guitar gets Low end. Tracks whose name says nothing stay dry. Whole words count, in any case. Each chain arrives with its macros, so one or two knobs (its macros, in `racks.get`) take it further or pull it back. A track that already has an effect is left alone. One undo step (\"Effects by name\"), none when nothing changes; `slot.changed` follows for each track that got a chain. The presets are built from Faust effects: a build without Faust picks nothing. Useful after `tracks.instrumentsByName`, when a sketch has its sounds and is still dry.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (A track whose name says nothing stays dry): {\"tracks\":[\"drums\"]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "tracks": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track's id, such as \"drums\"."
          },
          "maxItems": 256,
          "description": "The tracks to look at. Default: every track."
        },
        "apply": {
          "type": "boolean",
          "default": true,
          "description": "False only looks: the result lists what would be chosen and nothing changes."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_roughLevels",
    "method": "tracks.roughLevels",
    "description": "Set a first balance of the tracks by what each part is.\n\nA sketch whose faders nobody has touched has every part equally loud. This sets each track's `gain`, as `tracks.update` does, by its `role`: drum tracks (a trigger track, a track with the Drum Machine, or one named Kick, Snare, Drums, Kit, Perc or Beat) at 0.8, the `bass` (a track named Bass or Sub, or a MIDI track whose notes lie low) and the `lead` (a track named Lead, Vox, Vocal, Voice, Melody or Solo) at 0.7, and every other track with clips, the `support`, at 0.5. Tracks named in `tracks` only, or every track; signal tracks and tracks without clips are passed over. One undo step. It returns the tracks whose gain changed; an empty list means they were already there. It goes by names and notes and does not listen: it is a place to start mixing from, not a mix. `tracks.spreadPans` is its companion for left and right. In the app it is Set rough levels by part on a track header's menu. Refused when fewer than two tracks have clips.\n\nCan fail with: 1001 Not found; 1004 Invalid value.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "tracks": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track's id, such as \"drums\"."
          },
          "maxItems": 256,
          "description": "The tracks to balance. Default: every track."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_levelByListening",
    "method": "tracks.levelByListening",
    "description": "Set the balance of the tracks by listening to the song.\n\n`tracks.roughLevels` guesses a balance from names and notes; this one hears it. The song is rendered in the background, faster than it plays and without a sound, and each track's loudness is measured before its fader over the stretches where it plays. When the render ends the faders (`gain`, as `tracks.update` sets it) are put so the parts sit as the rough levels mean them to, whatever each instrument's own loudness: drums in front, the `bass` and the `lead` just under them, the `support` further back, in the ratios 0.8, 0.7 and 0.5. The track that needs the most fader ends at 0.8 and the others come down under it. Tracks named in `tracks` only, or every track; muted tracks, tracks that stay silent, signal tracks and tracks without clips are left alone, and solo is ignored. The call returns at once with `running` true: wait for the `tracks.listening` event that says `finished`, or ask `tracks.listening` until it does, which then lists what was heard and where each fader went. The faders move in one undo step (\"Levels by listening\") and `track.changed` is sent for each when the listen ends; a second listen of the same song moves nothing. With `marker` only that section is heard, which is quicker and balances the tracks as they sound there (a chorus, where everyone plays, says more than a whole song with a long quiet intro); tracks without a clip in the section keep their faders. In the app it is Set levels by listening on a track header's menu, and Set levels by listening to this section on a marker's. Refused when fewer than two tracks have clips, and while an export or another listen runs.\n\nCan fail with: 1001 Not found; 1004 Invalid value.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "tracks": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track's id, such as \"drums\"."
          },
          "maxItems": 256,
          "description": "The tracks to balance against each other. Default: every track."
        },
        "marker": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "Listen to this marker's section only (to its end marker, the next marker or the end of the song). The tracks with clips there are balanced as they sound in it. Default: the whole song."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_listening",
    "method": "tracks.listening",
    "description": "Get the progress and the result of the current or last listen for levels.\n\nWhat `tracks.levelByListening` is doing or did: `running` with its `progress` while the song is rendered, then `finished` with the `tracks` that were heard, each with its `role`, its `loudness` before the fader, the `gain` its fader was put at and whether that `changed` it. `error` says why a listen ended without a balance (fewer than two tracks made a sound).",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_setInput",
    "method": "tracks.setInput",
    "description": "Choose a track's inputs.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Record from input 1): {\"track\":\"drums\",\"left\":0}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "left": {
          "type": "integer",
          "minimum": -1,
          "maximum": 255,
          "description": "Audio input channel from 0, or -1 for none."
        },
        "right": {
          "type": "integer",
          "minimum": -1,
          "maximum": 255,
          "description": "Second channel for a stereo input, or -1 for mono. Default -1."
        },
        "midi": {
          "type": "boolean",
          "description": "True to take notes from the MIDI inputs. Default false."
        }
      },
      "required": [
        "track",
        "left"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "slots_set",
    "method": "slots.set",
    "description": "Put an instrument or effect in a track's slot, or empty it.\n\nLoading happens in the background while audio keeps playing; the old processor crossfades into the new one. The result says loading is under way; slot.changed reports when it is done, and session.error if it failed. Faust needs the \"faust\" capability, plugins the \"plugins\" capability (see session.hello). This is how every instrument (slot 0) and audio effect (slot 1 and up) is used, on any track: a new sound is a module for a slot, never a new track kind.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1003 Capability unavailable; 1007 Only from this computer; 1010 Show-safe mode is on.\n\nExample (Put the synth on the drums): {\"track\":\"drums\",\"slot\":0,\"kind\":\"builtin\",\"name\":\"synth\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "0 is the instrument slot; 1 and up are the insert effects, in order. A slot past the end of the chain grows it (to at most 127), with empty slots between."
        },
        "kind": {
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
        "name": {
          "type": "string",
          "maxLength": 200,
          "description": "Built-in name (synth, sampler, click, tone, looper, ltc, tuner), or a display name for Faust code or a WebAssembly module."
        },
        "code": {
          "type": "string",
          "maxLength": 1000000,
          "description": "Faust source code, for kind faust; or the module's bytes in base64, for kind wasm."
        },
        "path": {
          "type": "string",
          "maxLength": 4096,
          "description": "A .dsp file (kind faust), a .wasm file (kind wasm), a .clap file (kind clap), or for the built-in sampler a WAV file (played at the pitch of each note) or a folder of WAV files (a kit, one file per note from 36 up; a name starting with a note number or name such as \"38 snare\" or \"D2 snare\" picks the note). Faust and WebAssembly files are reloaded when they change. Only from programs on this computer."
        },
        "pluginId": {
          "type": "string",
          "maxLength": 1000,
          "description": "The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded."
        },
        "sandbox": {
          "type": "boolean",
          "default": false,
          "description": "For plugins: run it in its own process, so a crash or a hang there cannot take Signalbox down (the slot goes silent, or passes audio through for an effect, until it is loaded again). Adds no latency, a little CPU per block. Desktop app on macOS and Linux."
        }
      },
      "required": [
        "track",
        "slot",
        "kind"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_addMidi",
    "method": "clips.addMidi",
    "description": "Add a MIDI clip to a track.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (A one-bar clip with middle C): {\"track\":\"drums\",\"start\":0,\"length\":4,\"notes\":[{\"start\":0,\"length\":0.5,\"pitch\":60,\"velocity\":0.8}]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "start": {
          "type": "number",
          "minimum": 0,
          "description": "Where the clip starts, in quarters on the track's clock."
        },
        "length": {
          "type": "number",
          "exclusiveMinimum": 0,
          "maximum": 100000,
          "description": "Clip length in quarters."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "object",
            "required": [
              "start",
              "length",
              "pitch"
            ],
            "additionalProperties": false,
            "properties": {
              "start": {
                "type": "number",
                "minimum": 0,
                "description": "Quarters from the clip start."
              },
              "length": {
                "type": "number",
                "exclusiveMinimum": 0,
                "description": "Quarters."
              },
              "pitch": {
                "type": "integer",
                "minimum": 0,
                "maximum": 127,
                "description": "MIDI note number; 60 is middle C."
              },
              "velocity": {
                "type": "number",
                "minimum": 0,
                "maximum": 1,
                "description": "0 to 1. Default 0.8."
              },
              "chance": {
                "type": "number",
                "minimum": 0,
                "maximum": 1,
                "description": "How likely the note is to play each time it comes round (drum machine probability). Default 1, always."
              },
              "expression": {
                "type": "array",
                "items": {
                  "type": "object",
                  "required": [
                    "at",
                    "type",
                    "value"
                  ],
                  "additionalProperties": false,
                  "properties": {
                    "at": {
                      "type": "number",
                      "minimum": 0,
                      "description": "Quarters from the note's start."
                    },
                    "type": {
                      "type": "string",
                      "enum": [
                        "bend",
                        "pressure",
                        "timbre"
                      ],
                      "description": "`bend` is the note's pitch bend, `pressure` how hard it is pressed, `timbre` its brightness (MIDI CC 74)."
                    },
                    "value": {
                      "type": "number",
                      "minimum": -48,
                      "maximum": 48,
                      "description": "Bend: semitones, -48 to 48. Pressure: 0 to 1. Timbre: 0 to 1, 0.5 in the middle."
                    }
                  }
                },
                "maxItems": 4096,
                "description": "The note's own expression (MPE): values move in a straight line between points of the same type and hold after the last. A clip with any plays every note on a MIDI channel of its own (2 to 16), so each bends by itself. Left out for a plain note."
              }
            }
          },
          "maxItems": 100000,
          "description": "The notes. Default none."
        }
      },
      "required": [
        "track",
        "start",
        "length"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_addAudio",
    "method": "clips.addAudio",
    "description": "Add an audio file to a track as a clip.\n\nThe file is read into memory and copied into the project folder when the project is saved.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1007 Only from this computer; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "file": {
          "type": "string",
          "minLength": 1,
          "maxLength": 4096,
          "description": "Path to a WAV file on this computer. Only from programs on this computer."
        },
        "start": {
          "type": "number",
          "minimum": 0,
          "description": "Where the clip starts, in quarters on the track's clock."
        }
      },
      "required": [
        "track",
        "file",
        "start"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_setNotes",
    "method": "clips.setNotes",
    "description": "Replace a MIDI clip's notes.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Two notes): {\"track\":\"drums\",\"clip\":\"c1\",\"notes\":[{\"start\":0,\"length\":1,\"pitch\":62,\"velocity\":0.9},{\"start\":2,\"length\":1,\"pitch\":65,\"velocity\":0.7}]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "object",
            "required": [
              "start",
              "length",
              "pitch"
            ],
            "additionalProperties": false,
            "properties": {
              "start": {
                "type": "number",
                "minimum": 0,
                "description": "Quarters from the clip start."
              },
              "length": {
                "type": "number",
                "exclusiveMinimum": 0,
                "description": "Quarters."
              },
              "pitch": {
                "type": "integer",
                "minimum": 0,
                "maximum": 127,
                "description": "MIDI note number; 60 is middle C."
              },
              "velocity": {
                "type": "number",
                "minimum": 0,
                "maximum": 1,
                "description": "0 to 1. Default 0.8."
              },
              "chance": {
                "type": "number",
                "minimum": 0,
                "maximum": 1,
                "description": "How likely the note is to play each time it comes round (drum machine probability). Default 1, always."
              },
              "expression": {
                "type": "array",
                "items": {
                  "type": "object",
                  "required": [
                    "at",
                    "type",
                    "value"
                  ],
                  "additionalProperties": false,
                  "properties": {
                    "at": {
                      "type": "number",
                      "minimum": 0,
                      "description": "Quarters from the note's start."
                    },
                    "type": {
                      "type": "string",
                      "enum": [
                        "bend",
                        "pressure",
                        "timbre"
                      ],
                      "description": "`bend` is the note's pitch bend, `pressure` how hard it is pressed, `timbre` its brightness (MIDI CC 74)."
                    },
                    "value": {
                      "type": "number",
                      "minimum": -48,
                      "maximum": 48,
                      "description": "Bend: semitones, -48 to 48. Pressure: 0 to 1. Timbre: 0 to 1, 0.5 in the middle."
                    }
                  }
                },
                "maxItems": 4096,
                "description": "The note's own expression (MPE): values move in a straight line between points of the same type and hold after the last. A clip with any plays every note on a MIDI channel of its own (2 to 16), so each bends by itself. Left out for a plain note."
              }
            }
          },
          "maxItems": 100000,
          "description": "The new notes."
        }
      },
      "required": [
        "track",
        "clip",
        "notes"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_quantize",
    "method": "clips.quantize",
    "description": "Pull a MIDI clip's notes toward the grid.\n\nMoves note starts (and ends, when asked) toward the nearest grid line. Grid lines count from quarter 0 of the track's clock, so a clip that starts off the grid still lands on the timeline's grid. One undo step (\"Quantize\"); nothing is recorded when no note moves. This edits the notes; a track's swing (tracks.update) only changes how they play.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Sixteenths): {\"track\":\"drums\",\"clip\":\"c1\",\"grid\":0.25}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "grid": {
          "type": "number",
          "exclusiveMinimum": 0,
          "maximum": 64,
          "default": 0.25,
          "description": "Quarters between grid lines: 1 is quarter notes, 0.5 eighths, 0.25 sixteenths, 0.3333 eighth triplets."
        },
        "strength": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "default": 1,
          "description": "How far each note moves toward its line: 1 lands on it, 0.5 goes halfway."
        },
        "swing": {
          "type": "number",
          "minimum": 0,
          "maximum": 0.75,
          "default": 0,
          "description": "Every second grid line sits this share of a step late. 0 is straight; 0.3333 puts it on the triplet."
        },
        "ends": {
          "type": "boolean",
          "default": false,
          "description": "Also move note ends to the grid. A note is never made shorter than one step."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to glide. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_glide",
    "method": "clips.glide",
    "description": "Slide each note of a MIDI clip into the note after it.\n\nGives each note a bend of its own (note expression, MPE) over its last `glide` quarters, at most its second half, that lands on the pitch of the note that follows, the way a singer or a fretless bass joins two notes. The note that follows is the next to start among the chosen notes, as this one ends or up to a sixteenth after; of several starting together, the nearest in pitch. A note's earlier bend is replaced; notes with nothing to slide to are left alone. One undo step (\"Glide\"); nothing is recorded when no note changes.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Join a three-note line): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "glide": {
          "type": "number",
          "minimum": 0,
          "maximum": 64,
          "default": 0.25,
          "description": "How long the slide takes, in quarters, at the end of each note."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to strum; only these count as chords. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_legato",
    "method": "clips.legato",
    "description": "Make each note of a MIDI clip last until the next one starts.\n\nSets each note's length so it ends where the next note starts (the next start after its own among the notes looked at), so a line has no gaps and no overlaps. Notes of a chord all reach the next start; the last notes keep their length. One undo step (\"Legato\"); nothing is recorded when no note changes.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Close the gaps in a line): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on; only these count as the line. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_fromChords",
    "method": "clips.fromChords",
    "description": "Write the chords along a track's clock into a new MIDI clip on the track.\n\nTurns the chord lane into something to hear and edit. `part` picks what is written: `chords` plays every tone of each chord in one register (F3 up to E4), so one chord leads to the next with little movement; `bass` plays the root, or the bass note of a slash chord, low; `arpeggio` plays the tones from middle C up, one after another in eighths. Five more give the part a rhythm, counted from where each chord starts: `stabs` plays the chord short on every quarter, `offbeat` on the eighth between quarters, `strum` strums it like a rhythm guitar (down on beats 1, 2 and 4 of each four quarters counted from the bar line, up on the eighths between: down, down up, up down up; the up strokes are softer and take the top three notes, and each stroke is spread a little from note to note), `bassEighths` the bass note in eighths, `bassFifths` the bass note and the fifth above it turn about, in quarters, `bassOctaves` the bass note in eighths, low on each quarter and an octave up on the eighth after it, and `bassWalk` walks up the chord in quarters (root, third, fifth, then its seventh or sixth) and steps to a semitone from the next chord's bass note on the last quarter before it. In 6/8, 9/8 and 12/8, where the beat is a dotted quarter, these parts count in those beats: `stabs`, `bassFifths` and `bassWalk` land on each beat, `offbeat` and the upper octave of `bassOctaves` on the two eighths after it, and `strum` goes down on each beat and up on its last eighth; the `melody` uses rhythms of dotted beats. `melody` sketches a tune above the chords in four-bar phrases: long notes on tones of the chord, short ones stepping between them through the clock's key (through the chord when there is no key), and each phrase ending on its chord's root; the same chords always give the same tune, so treat it as a first draft to edit. `bassKick` locks the bass to the kick drum: a bass note of the chord in force on every kick (note 36 or 35) that the drum tracks on the same clock play in the stretch, each held until the next kick or for a quarter; it is refused when no kick plays there. `pedal` holds one low note under every chord, the note a bass or an organ keeps while the harmony moves above it: the first note of the clock's key, or the root of the first chord when the clock has no key, struck again where each chord starts. `line` writes one long note a chord, the slow inner line a string or pad voice plays: the chord's third or its seventh (the sixth or the fifth when it has no seventh), whichever is nearest the note before, so it moves by a step or holds a shared tone (Dm7 G7 Cmaj7 gives F, F, E). `answer` writes an answering line: wherever the highest other pitched part on the clock rests for a quarter or more after its first note, or holds one note for close to two quarters or longer (then from an eighth after that note starts), a short phrase of up to four eighth notes climbs the chord in force from G3 and holds its last note, leaving an eighth free before that part comes back in; it is refused when no other part plays in the stretch or when that part never rests for a beat or holds a long note. `harmony` writes a second voice under that same highest part: a note for each of its notes, with the same start and length, on the nearest tone of the chord in force a minor third to a major sixth below, a little softer; it is refused when no other part plays in the stretch. A chord that lasts longer than a bar is played again at each bar, and a stretch with no chord stays empty. The clip is named after the part and takes one undo step. The notes are ordinary notes: change them, or run the other note tools on them.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A bass line under two bars of chords): {\"track\":\"drums\",\"part\":\"bass\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track that holds MIDI clips. The chords are those of its clock."
        },
        "part": {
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
          "default": "chords",
          "description": "What to write. Default chords. `afterbeats` plays the chord short on every beat of the bar but the first, the answer to a bass on the one (a waltz's chords)."
        },
        "from": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "Where the clip starts, in quarters of the track's clock. Default: the first chord."
        },
        "to": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "Where it ends. Default: the end of the bar the last chord starts in."
        },
        "variation": {
          "type": "integer",
          "minimum": 0,
          "maximum": 7,
          "default": 0,
          "description": "For the `melody` part: which of eight tunes to write over the same chords. 0 is the first; the others start from another note, order the bars' rhythms differently or turn the phrases the other way. For the `arpeggio` part: the shape, 0 up (the default), 1 down, 2 up and down, 3 broken (low, top, middle, top), 4 up in sixteenths, 5 up over two octaves; 6 and 7 are 0 and 1 again. Other parts ignore it."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_partsFromChords",
    "method": "clips.partsFromChords",
    "description": "Write a part from a clock's chords on every empty track that follows it.\n\nA chord chart to a playable sketch in one call, and one undo step. Among the tracks that follow the clock and hold MIDI clips, each one with no clip in the stretch gets a part: the track with `bass` in its name a bass line of roots and fifths (`bassFifths`), the other pitched tracks a part each by name (Keys, Piano or Chords block `chords`, or a Pad, Organ, Strings or Choir when no such track is there; Arp, Pluck, Harp or Kalimba an `arpeggio`; Lead, Melody, Flute or Voice a `melody` sketch; Guitar, Strum, Ukulele or Banjo strummed chords (`strum`); a Pad, Organ, Strings or Choir beside a chord track a slow `line`), and up to three tracks whose names say nothing the chords, arpeggio and melody still free, in track order, and the first drum track (a trigger track, a MIDI track with the Drum Machine, or one with Drum, Kit, Perc or Beat in its name) a stock beat as a pattern clip (`beat`; the Backbeat unless `beat` names another). A track that already has a clip in the stretch is left alone, so calling it again fills only what is still empty. The parts are those of `clips.fromChords`; the clips are ordinary clips to edit afterwards.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A beat under two bars of chords): {\"clock\":\"a\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock whose chords to write. Default: the first clock."
        },
        "from": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "Where the clips start, in quarters of the clock. Default: the first chord."
        },
        "to": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "Where they end. Default: the end of the bar the last chord starts in."
        },
        "beat": {
          "type": "string",
          "minLength": 1,
          "maxLength": 40,
          "description": "The stock beat for the drum track, by name in any case: Four on the floor, Backbeat, Half-time, Boom bap, Shuffle, Breakbeat, Trap, Bossa nova, One drop, Disco, Dembow, Motown, Two-step, Twelve-eight or Ride swing. Default: Backbeat. An unknown name is refused and the error lists the names."
        },
        "style": {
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
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_addEnding",
    "method": "clips.addEnding",
    "description": "End the song: one last held chord on every track that plays.\n\nA sketch that just stops sounds unfinished. This writes an ending at the bar line after the last MIDI clip on the clock: every track that follows the clock and has MIDI clips gets one more clip, `bars` long. Pitched tracks strike the home chord once and hold it (`chord`), a part whose notes lie low holds the chord's root (`bass`), and drum tracks (trigger tracks, tracks with the Drum Machine, and tracks with Drum, Kit, Perc or Beat in their name) play one kick with a crash on the downbeat (`hit`, a pattern clip one bar long). The home chord is the tonic chord of the clock's key at that place; without a key it is the first chord on the chord lane. One undo step. The clips are named Ending and are ordinary clips to edit.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A last kick and a held C chord after two bars): {\"clock\":\"a\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock whose tracks get the ending. Default: the first clock."
        },
        "bars": {
          "type": "integer",
          "minimum": 1,
          "maximum": 8,
          "default": 2,
          "description": "How long the last chord is held. Default 2."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_addCountIn",
    "method": "clips.addCountIn",
    "description": "Start the song with a count-in on the drum track.\n\nOne or two bars of the clock's first meter are inserted at the very start, so every clip, marker, chord, key change and automation point of the project moves later by that much, and the first drum track on the clock (a trigger track, a MIDI track with the Drum Machine, or one with Drum, Kit, Perc or Beat in its name) gets a clip named `Count-in` there, written as a pattern: rim clicks on every beat, or over two bars on every other beat and then on every beat (\"one, two, one two three four\"). The beats are the meter's own: three in 3/4, seven eighths in 7/8, the dotted beats of 9/8 and 12/8; in 6/8 one bar counts the six eighths and two bars the two dotted beats, then the eighths. It is an ordinary pattern clip to edit or mute afterwards. Refused when the clock has no drum track. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A bar of clicks before the song): {\"clock\":\"a\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock whose drum track counts in. Default: the first clock."
        },
        "bars": {
          "type": "integer",
          "enum": [
            1,
            2
          ],
          "default": 1,
          "description": "1 (the default) or 2 bars."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_transpose",
    "method": "clips.transpose",
    "description": "Move the notes of a MIDI clip up or down.\n\nMoves each note steps up (down when negative). A step is a semitone, or with inKey the next note of the key the track's clock is in where the clip starts (clocks.setKey); a note outside the key then counts from the key's nearest note, so a line moved in key stays in key. A note that would leave the 128 MIDI notes stays where it is. One undo step (\"Transpose\"); nothing is recorded when no note changes.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Up an octave): {\"track\":\"drums\",\"clip\":\"c1\",\"steps\":12}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "steps": {
          "type": "integer",
          "minimum": -127,
          "maximum": 127,
          "description": "How far: semitones, or steps of the key with inKey. 12 is an octave up, -12 an octave down (7 and -7 with inKey in a seven-note scale)."
        },
        "inKey": {
          "type": "boolean",
          "description": "True to move by steps of the clock's key where the clip starts. InvalidValue when the clock has no key there. Default false."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip",
        "steps"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_mirror",
    "method": "clips.mirror",
    "description": "Play a MIDI clip's notes backwards, or turn them upside down.\n\nWith axis `time` the notes play backwards within the stretch they cover, from the first start to the last end; each keeps its length, and a note's own expression runs backwards with it. With axis `pitch` the line turns upside down around the middle of its lowest and highest notes, so it stays in the same range. One undo step (\"Reverse\" or \"Invert\"). Returns how many notes changed and the clip.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Backwards): {\"track\":\"drums\",\"clip\":\"c1\",\"axis\":\"time\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "axis": {
          "type": "string",
          "enum": [
            "time",
            "pitch"
          ],
          "description": "`time` to reverse, `pitch` to invert."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip",
        "axis"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_divideNotes",
    "method": "clips.divideNotes",
    "description": "Divide a MIDI clip's notes into equal parts.\n\nEach note becomes `parts` notes of equal length filling the same time, so a held hi-hat becomes a roll and a long chord becomes a pulse. The pieces keep the note's pitch, velocity and chance; a note's own expression is dropped. A note whose pieces would be shorter than 1/64 of a quarter is left whole. Indices of notes change afterwards: read them from the returned clip. One undo step (\"Divide notes\").\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The second note into four): {\"track\":\"drums\",\"clip\":\"c1\",\"parts\":4,\"notes\":[1]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "parts": {
          "type": "integer",
          "minimum": 2,
          "maximum": 64,
          "description": "How many notes each becomes. 2 when left out."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_joinNotes",
    "method": "clips.joinNotes",
    "description": "Join a MIDI clip's touching notes of the same pitch into one.\n\nNotes of one pitch that touch or overlap become a single note from the first start to the last end, with the first one's velocity, chance and expression. It undoes `clips.divideNotes` and clears doubled notes left by recording over a part. Indices of notes change afterwards: read them from the returned clip. One undo step (\"Join notes\").\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Two touching notes become one): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_keepLine",
    "method": "clips.keepLine",
    "description": "Keep only the top or the bottom line of a MIDI clip's notes.\n\nTakes one line out of a part played in chords: the top line is the melody, the bottom line the bass. A note goes when another of the notes worked on sounds together with it and is higher (`top`) or lower (`bottom`); notes sounding alone stay. Duplicate the clip to another track first to give the line an instrument of its own and keep the chords. Indices of notes change afterwards: read them from the returned clip. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The melody over two chords): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "line": {
          "type": "string",
          "enum": [
            "top",
            "bottom"
          ],
          "description": "Which line stays. Default `top`."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_thin",
    "method": "clips.thin",
    "description": "Thin a MIDI clip's notes out: every other one, or only those on the beat.\n\n`everyOther` takes the notes (or `notes`) place by place, where notes starting within 1/64 of a quarter of each other are one place so a chord stays whole, and removes every second place; the first stays. `onBeats` removes every note that does not start within 1/32 of a whole quarter of the track's clock. `oddBars` keeps the notes that start in the first, third, fifth bar counted from the clip's start (in bars of the meter there) and `evenBars` those in the bars between: two copies of a part thinned the two ways, on two tracks, answer each other. Use it for a sparser copy of a busy part: a breakdown, a half-time hat. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Eighths become quarters): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "keep": {
          "type": "string",
          "enum": [
            "everyOther",
            "onBeats",
            "oddBars",
            "evenBars"
          ],
          "description": "What stays. Default `everyOther`."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_foldNotes",
    "method": "clips.foldNotes",
    "description": "Bring a MIDI clip's notes into a range of pitches by octaves.\n\nEach note (or each of `notes`) below `low` goes up by octaves until it is in the range, and each above `high` comes down; notes inside it stay. The note names do not change, so a part written for one instrument fits another: a bass line folded into 28 to 43 (E1 to G2), a tune folded into a kalimba's two octaves. The range has to span 11 semitones or more so every note name has a place. One undo step. Middle C is 60.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A line that wanders comes into the bass register): {\"track\":\"drums\",\"clip\":\"c1\",\"low\":28,\"high\":43}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "low": {
          "type": "integer",
          "minimum": 0,
          "maximum": 116,
          "description": "The lowest pitch of the range, as a MIDI note number."
        },
        "high": {
          "type": "integer",
          "minimum": 11,
          "maximum": 127,
          "description": "The highest pitch of the range, 11 or more above `low`."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip",
        "low",
        "high"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_applyRhythm",
    "method": "clips.applyRhythm",
    "description": "Play a MIDI clip in the rhythm of another clip.\n\nThe clip keeps its pitches where they sound and takes its note starts, lengths and velocities from the clip named in `rhythm`: these chords in that groove. The rhythm clip is read as it is heard (loops unrolled) and repeated end to end over this clip's length; its notes that start together count as one place, with the longest length and the loudest velocity among them. At each place the pitches sounding in this clip there are played; in a gap, those that started last before it. The rhythm clip can be on any track, so a drum clip gives its hits and a bass line its pushes, and it is not changed. One undo step. Refused when either clip has no notes or both names are the same clip.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A held third played where the other clip's kick falls): {\"track\":\"drums\",\"clip\":\"c1\",\"rhythm\":{\"track\":\"bells\",\"clip\":\"c2\"}}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "rhythm": {
          "type": "object",
          "additionalProperties": false,
          "required": [
            "track",
            "clip"
          ],
          "properties": {
            "track": {
              "type": "string",
              "minLength": 1,
              "maxLength": 64,
              "description": "A track's id, such as \"drums\"."
            },
            "clip": {
              "type": "string",
              "minLength": 1,
              "maxLength": 64,
              "description": "A clip's id, unique within the project."
            }
          },
          "description": "The clip whose rhythm to take."
        }
      },
      "required": [
        "track",
        "clip",
        "rhythm"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_describe",
    "method": "clips.describe",
    "description": "Say what a MIDI clip plays in a few facts: range, voices, grid, chords, key.\n\nFor a script or an agent that wants to know what a clip plays without reading every note. It looks at the notes as they are heard (a looped clip unrolled over its length) and returns how many there are, how many bars the clip lasts, the lowest and highest pitch, how many notes sound together at most (`voices`: 1 is a single line), and `grid`: the coarsest of 4, 2, 1, 0.5, 0.25 and 0.125 quarters that every note starts on, or null when the notes fit none of them (played freely, swung or in triplets). For a pitched part it adds the chords the clip plays in order (as `clocks.chordsFromClip` would write them), the key its notes point to (null when they are too few to tell) and `outsideKey`: the percent of its note time outside the key of the track's clock at the clip's start, null when the clock has no key. A clip on a drum track has `drums` true and leaves those three out (empty, null, null). `text` says the same in a sentence or two. Read-only; it never changes anything.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (A tune with a bass note under it): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_rotate",
    "method": "clips.rotate",
    "description": "Rotate a MIDI clip's notes: all start later or earlier, and those pushed off one end come round to the other.\n\nEvery note (or each of `notes`) starts `by` quarters later, or earlier when `by` is negative, and a note pushed past the end of the clip's content (its loop, when it loops) comes round to the front. The pattern keeps its length and its notes while its downbeat moves: a hat pattern turned by a sixteenth, a riff that starts on its second beat. A note that would pass the end is cut there. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A pattern turned one quarter later): {\"track\":\"drums\",\"clip\":\"c1\",\"by\":1}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "by": {
          "type": "number",
          "minimum": -256,
          "maximum": 256,
          "description": "Quarters to turn the notes by: positive is later, negative earlier."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip",
        "by"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_fitToChords",
    "method": "clips.fitToChords",
    "description": "Fit a MIDI clip's notes to the chords along its track's clock.\n\nEach note moves to the nearest tone of the chord in force where the note starts, on the clock the clip's track follows (ties go down; a slash chord's bass note counts as a tone). A melody or a bass line written over one progression is made to fit another this way. Notes before the first chord and under `N.C.` stay. The Scale MIDI effect does the same to notes as they are played; this writes it into the clip. One undo step. Refused when the clock has no chords.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A line over C then F): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_turnChords",
    "method": "clips.turnChords",
    "description": "Chord inversion: turn the chords of a MIDI clip into their next shape up or down.\n\nIn each chord (notes that start within an eighth of a quarter of one another, two or more of them), `up` lifts the lowest note by octaves until it sits on top, and `down` drops the highest note under the rest: the same chord in another shape, a little higher or lower. Call it again for the next inversion. `smooth` leads one chord into the next: each note of a chord goes to the octave nearest the middle of the chord before it (the first chord stays), so the chords sit close together. `open` spreads each chord of three or more pitches by dropping the second note from the top an octave (a drop 2 voicing), and `close` gathers each chord into the octave above its lowest note; neither moves a note onto a pitch the chord already holds. Single notes stay, and so does a note that would leave the MIDI range. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (C major to its first inversion; the single note stays): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "direction": {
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
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_arpeggiate",
    "method": "clips.arpeggiate",
    "description": "Arpeggiate: play the chords of a MIDI clip one note at a time.\n\nEach chord (notes that start within an eighth of a quarter of one another, two or more pitches) is replaced by single notes, one every `step` quarters from the chord's start to where its longest note ends, going round the chord's pitches `up`, `down`, or up and back (`upDown`, the top and bottom not repeated). Each note takes the velocity of the chord's note of that pitch; note expression on the chord is dropped. Single notes stay, and so does a chord too short for two steps. The notes that stay come first in the clip's list, then the new ones in time order, so indices into the notes change. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (C major as eighth notes going up; the single note stays): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "step": {
          "type": "number",
          "exclusiveMinimum": 0,
          "maximum": 64,
          "description": "Quarters from one note to the next. Default 0.5, an eighth note."
        },
        "order": {
          "type": "string",
          "enum": [
            "up",
            "down",
            "upDown"
          ],
          "description": "`up`, `down` or `upDown`. Default `up`."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_harmonize",
    "method": "clips.harmonize",
    "description": "Add a harmony: a second note with each note of a MIDI clip, a third, a sixth or an octave away.\n\nFor each note a new note is added that starts and ends with it, a little softer. Thirds and sixths are counted in the key of the track's clock where the clip starts, so they are major or minor as the key asks and a note outside the key counts from the scale note nearest to it; they are refused when the clock has no key there. Octaves need no key. A note whose harmony would leave the MIDI range, or that already has a note there, gets none. The new notes follow the old ones in the clip's list, so indices of the old notes hold. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A melody doubled an octave above): {\"track\":\"drums\",\"clip\":\"c1\",\"interval\":\"octaveAbove\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "interval": {
          "type": "string",
          "enum": [
            "thirdAbove",
            "thirdBelow",
            "sixthAbove",
            "sixthBelow",
            "octaveAbove",
            "octaveBelow"
          ],
          "default": "thirdAbove",
          "description": "Default thirdAbove."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_echo",
    "method": "clips.echo",
    "description": "Echo a MIDI clip's notes: each one again and again, softer every time.\n\nAfter each note (or each of `notes`) come `repeats` copies, `step` quarters apart, each `decay` times as loud as the one before, like a delay written into the notes so each echo can be moved or removed. A copy that would start at or after the end of the clip's content (the loop, when the clip loops) is left out, and so is one that would start where a note of its pitch already starts. The new notes follow the old ones in the list. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A note with two echoes a quarter apart): {\"track\":\"drums\",\"clip\":\"c1\",\"step\":1,\"repeats\":2,\"decay\":0.5}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "step": {
          "type": "number",
          "minimum": 0.015625,
          "maximum": 16,
          "default": 0.5,
          "description": "Quarters between a note and its echo, and between echoes. Default 0.5, an eighth."
        },
        "repeats": {
          "type": "integer",
          "minimum": 1,
          "maximum": 16,
          "default": 3,
          "description": "How many echoes each note gets. Default 3."
        },
        "decay": {
          "type": "number",
          "minimum": 0.1,
          "maximum": 1,
          "default": 0.6,
          "description": "Each echo's loudness as a share of the one before. Default 0.6."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_setNoteLengths",
    "method": "clips.setNoteLengths",
    "description": "Make a MIDI clip's notes shorter or longer, or all one length.\n\nGive `scale` to multiply each note's length (0.5 is staccato, 2 twice as long) or `length` to give every note that many quarters; exactly one of them. Starts stay where they are. Lengths are kept from 1/64 of a quarter up. One undo step (\"Note lengths\").\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Staccato): {\"track\":\"drums\",\"clip\":\"c1\",\"scale\":0.5}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "scale": {
          "type": "number",
          "exclusiveMinimum": 0,
          "maximum": 64,
          "description": "How many times as long each note becomes."
        },
        "length": {
          "type": "number",
          "exclusiveMinimum": 0,
          "maximum": 4096,
          "description": "The length for every note, in quarters."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_setVelocities",
    "method": "clips.setVelocities",
    "description": "Make a MIDI clip's notes louder or softer, or shape them into a crescendo.\n\nWithout `from` and `to`, each note's velocity becomes velocity x `scale` + `offset`. With both, the notes go in a straight line from `from` at the first note to `to` at the last: a crescendo, its opposite, or one level for all when the two are equal. Velocities stay from 0.01 to 1. One undo step (\"Velocity\"). Returns how many notes changed and the clip. With `accent` the notes on the beat (or on the first beat of each bar, with `accentOn` `bar`) get louder and the rest a little softer, which gives a flat part a pulse.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Half as hard): {\"track\":\"drums\",\"clip\":\"c1\",\"scale\":0.5}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "scale": {
          "type": "number",
          "minimum": 0,
          "maximum": 16,
          "default": 1,
          "description": "Multiply each velocity by this. Default 1."
        },
        "offset": {
          "type": "number",
          "minimum": -1,
          "maximum": 1,
          "default": 0,
          "description": "Then add this. Default 0."
        },
        "from": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "description": "The velocity of the first note, for a ramp. Needs to."
        },
        "to": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "description": "The velocity of the last note, for a ramp. Needs from."
        },
        "accent": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "description": "How much louder the notes on the beat become (0 to 1 of full velocity); every other note gets half of this softer. Applied after the scale, offset or ramp."
        },
        "accentOn": {
          "type": "string",
          "enum": [
            "beat",
            "bar"
          ],
          "description": "Which notes `accent` lifts: those on each `beat` (a quarter of the track's clock, the default) or only those on the first beat of each `bar`."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_scaleNotes",
    "method": "clips.scaleNotes",
    "description": "Play a MIDI clip's notes at half speed, double speed or anything between.\n\nMakes notes last factor times as long and sit factor times as far apart: 2 is half speed, 0.5 double speed. Without notes the whole clip is stretched (its notes, controller points, length, loop and offset), so it plays the same music in factor times the time; clips after it on the lane are not moved. With notes only those move, measured from the earliest of them, and the clip grows to the next quarter that holds them if they pass its end. One undo step (\"Change speed\").\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Half speed): {\"track\":\"drums\",\"clip\":\"c1\",\"factor\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "factor": {
          "type": "number",
          "minimum": 0.0625,
          "maximum": 16,
          "description": "How many times as long: 2 for half speed, 0.5 for double speed. From 1/16 to 16."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to work on. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip",
        "factor"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_double",
    "method": "clips.double",
    "description": "Make a MIDI clip twice as long by writing what it plays a second time.\n\nCopies the clip's notes and controller points one content length later and doubles the clip, so it sounds the same as before, twice, and the second half is there to vary: a one-bar beat becomes a two-bar beat with a different ending. The content is the clip's loop when it loops (the loop doubles; the clip grows only when it showed exactly one pass), else the part the clip shows (the clip doubles). A clip after it on the lane is pushed along. A pattern clip is refused: double its text instead. One undo step (\"Double clip\").\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (One bar becomes two): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_humanize",
    "method": "clips.humanize",
    "description": "Loosen the timing and velocity of a MIDI clip's notes.\n\nMoves each note's start a little earlier or later and its velocity a little up or down, by chance, so a line drawn on the grid sounds played. Starts never go below 0 and velocities stay from 0.05 to 1. Give `seed` to get the same result every time; without it every call differs. One undo step (\"Humanize\").\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Loosen two hits): {\"track\":\"drums\",\"clip\":\"c1\",\"seed\":7}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "timing": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "default": 0.02,
          "description": "The furthest a start moves, in quarters, either way. 0.02 is about ten milliseconds at 120 bpm."
        },
        "velocity": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "default": 0.08,
          "description": "The furthest a velocity moves, either way."
        },
        "seed": {
          "type": "integer",
          "minimum": 0,
          "maximum": 4294967295,
          "description": "A number that fixes the chance: the same seed on the same notes gives the same result."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to humanize. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_strum",
    "method": "clips.strum",
    "description": "Strum the chords of a MIDI clip.\n\nWhere two or more notes start together, each starts `step` quarters after the one below it (above it with `down`), the way a hand crosses the strings. The notes still end where they ended, and none is made shorter than `step`. Single notes are left alone. One undo step (\"Strum\"); nothing is recorded when there are no chords.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Strum a C major chord): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "step": {
          "type": "number",
          "exclusiveMinimum": 0,
          "maximum": 4,
          "default": 0.0625,
          "description": "Quarters between one note of a chord and the next: 0.0625 is a sixty-fourth note."
        },
        "down": {
          "type": "boolean",
          "default": false,
          "description": "Strum from the highest note down."
        },
        "notes": {
          "type": "array",
          "items": {
            "type": "integer",
            "minimum": 0
          },
          "maxItems": 100000,
          "description": "Indices into the clip's notes to strum; only these count as chords. Leave out for every note."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_move",
    "method": "clips.move",
    "description": "Move a clip.\n\nA clip dropped inside an earlier clip on its lane lands at that clip's end. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Move to bar 2): {\"track\":\"drums\",\"clip\":\"c1\",\"start\":4}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "start": {
          "type": "number",
          "minimum": 0,
          "description": "New start in quarters on the track's clock."
        }
      },
      "required": [
        "track",
        "clip",
        "start"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_setLength",
    "method": "clips.setLength",
    "description": "Change a MIDI clip's length.\n\nClips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Make it two bars): {\"track\":\"drums\",\"clip\":\"c1\",\"length\":8}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "length": {
          "type": "number",
          "exclusiveMinimum": 0,
          "maximum": 100000,
          "description": "New length in quarters."
        }
      },
      "required": [
        "track",
        "clip",
        "length"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_remove",
    "method": "clips.remove",
    "description": "Remove a clip.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Remove clip c1): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_get",
    "method": "mixer.get",
    "description": "Get the groups, the mix outputs and the delay the mix adds.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_addBus",
    "method": "mixer.addBus",
    "description": "Add a group with no children (a return for sends): it sums whatever is routed or sent to it and goes to the main group. Same as mixer.addGroup with kind sum.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1005 Limit reached; 1010 Show-safe mode is on.\n\nExample (Add a reverb bus): {\"name\":\"Reverb\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "name": {
          "type": "string",
          "maxLength": 200,
          "description": "Display name."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_removeBus",
    "method": "mixer.removeBus",
    "description": "Remove a group (same as mixer.removeGroup): its children move to where it went; sends to it turn off.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Remove a bus): {\"bus\":\"g1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "bus": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The bus."
        }
      },
      "required": [
        "bus"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_updateBus",
    "method": "mixer.updateBus",
    "description": "Change a bus's settings. Only the settings you pass change.\n\nCan fail with: 1001 Not found.\n\nExample (Turn the main group down (\"master\" still names it)): {\"bus\":\"master\",\"gain\":0.5}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "bus": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The bus."
        },
        "name": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "Display name."
        },
        "gain": {
          "type": "number",
          "minimum": 0,
          "maximum": 4,
          "description": "Linear gain, 1 for unity."
        },
        "pan": {
          "type": "number",
          "minimum": -1,
          "maximum": 1,
          "description": "-1 for left, 0 for centre, 1 for right."
        },
        "muted": {
          "type": "boolean",
          "description": "True to silence it."
        },
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock its automation follows."
        }
      },
      "required": [
        "bus"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_setBusSlot",
    "method": "mixer.setBusSlot",
    "description": "Put an effect in one of a bus's insert slots, or empty it.\n\nUnlike track slots, bus effects load before the call returns. Faust needs the \"faust\" capability, plugins the \"plugins\" capability.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1003 Capability unavailable; 1007 Only from this computer; 1010 Show-safe mode is on.\n\nExample (Empty a slot): {\"bus\":\"master\",\"slot\":0,\"kind\":\"\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "bus": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The bus."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "0 and up, in order. A slot past the end of the chain grows it (to at most 127)."
        },
        "kind": {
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
        "name": {
          "type": "string",
          "maxLength": 200,
          "description": "A display name, or the built-in name."
        },
        "code": {
          "type": "string",
          "maxLength": 200000,
          "description": "Faust source code, for kind faust."
        },
        "path": {
          "type": "string",
          "maxLength": 4096,
          "description": "A .dsp file on this computer, for kind faust. Only from programs on this computer."
        },
        "pluginId": {
          "type": "string",
          "maxLength": 1000,
          "description": "The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded."
        }
      },
      "required": [
        "bus",
        "slot",
        "kind"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_strip",
    "method": "mixer.strip",
    "description": "Get the routing, sends and automation of a track, a bus or the master bus.\n\nCan fail with: 1001 Not found.\n\nExample (A track's routing): {\"strip\":\"drums\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a bus id or \"master\"."
        }
      },
      "required": [
        "strip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_setOutput",
    "method": "mixer.setOutput",
    "description": "Send a track or group somewhere: into a group, to a pair of outputs, or nowhere. This is how strips move between groups.\n\nA group cannot go into itself or into a group inside it.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Route the drums to a bus): {\"track\":\"drums\",\"bus\":\"g1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track or group. (Called track for older clients; any strip id works.)"
        },
        "bus": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "Where it goes: a group id, out:1-2, out:3-4, ..., or none. (Called bus for older clients.)"
        }
      },
      "required": [
        "track",
        "bus"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_setMixTarget",
    "method": "mixer.setMixTarget",
    "description": "Choose which pair of outputs is \"the mix\": what the loudness meter measures and what export renders as the mix.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Measure outputs 3-4): {\"output\":\"out:3-4\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "output": {
          "type": "string",
          "minLength": 1,
          "maxLength": 16,
          "description": "out:1-2, out:3-4, ..."
        }
      },
      "required": [
        "output"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_setSend",
    "method": "mixer.setSend",
    "description": "Set one of a track's four sends: a copy of its audio at some level to a bus.\n\nCan fail with: 1001 Not found.\n\nExample (Send the bells to the reverb): {\"track\":\"bells\",\"index\":0,\"bus\":\"g1\",\"level\":0.5}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "index": {
          "type": "integer",
          "minimum": 0,
          "maximum": 3,
          "description": "0 to 3."
        },
        "bus": {
          "type": "string",
          "maxLength": 64,
          "description": "A sum group, or empty to turn the send off."
        },
        "level": {
          "type": "number",
          "minimum": 0,
          "maximum": 4,
          "description": "Linear level, 1 for unity."
        },
        "preFader": {
          "type": "boolean",
          "description": "True to send before the track's gain, pan and mute. Default false."
        }
      },
      "required": [
        "track",
        "index",
        "bus"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_setAutomation",
    "method": "mixer.setAutomation",
    "description": "Replace one automation lane of a track, a bus or the master bus.\n\nValues between points ramp (bent by a point's curve) unless a point has step true. Before the first point the lane holds the first value, after the last the last value. Positions are quarters on the strip's clock (a track's own clock, or the group's clock). Any control a strip shows can have a lane (see AutomationTarget).\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Fade the drums in over a bar): {\"strip\":\"drums\",\"target\":\"gain\",\"points\":[{\"quarter\":0,\"value\":0},{\"quarter\":4,\"value\":1}]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a bus id or \"master\"."
        },
        "target": {
          "type": "string",
          "description": "What the lane moves.",
          "minLength": 1,
          "maxLength": 300
        },
        "points": {
          "type": "array",
          "maxItems": 100000,
          "items": {
            "type": "object",
            "required": [
              "quarter",
              "value"
            ],
            "additionalProperties": false,
            "properties": {
              "quarter": {
                "type": "number",
                "minimum": 0,
                "description": "Where, in quarter notes on the strip's clock."
              },
              "value": {
                "type": "number",
                "description": "Gain is linear (0 to 4), pan -1 to 1, mute 0 or 1, send level 0 to 4, parameters in their own range; intensity, mix and bypass 0 to 1; values and ports in their control's range."
              },
              "step": {
                "type": "boolean",
                "description": "True to hold this value until the next point instead of ramping to it. Default false."
              },
              "curve": {
                "type": "number",
                "minimum": -1,
                "maximum": 1,
                "description": "Bend of the ramp to the next point: 0 (the default) is a straight line, above 0 starts slowly and speeds up, below 0 starts fast and eases in."
              }
            }
          },
          "description": "The points, in any order. An empty list removes the lane."
        }
      },
      "required": [
        "strip",
        "target",
        "points"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_setAutomationEnabled",
    "method": "mixer.setAutomationEnabled",
    "description": "Turn a strip's automation on or off.\n\nCan fail with: 1001 Not found.\n\nExample (Ignore the drums' automation): {\"strip\":\"drums\",\"enabled\":false}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a bus id or \"master\"."
        },
        "enabled": {
          "type": "boolean",
          "description": "False to ignore the automation."
        }
      },
      "required": [
        "strip",
        "enabled"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_parameters",
    "method": "mixer.parameters",
    "description": "List the parameters of the instrument or effect in a slot, with their values.\n\nBuilt-in instruments, Faust modules (their sliders, knobs and buttons) and plugins have parameters. An empty slot has none.\n\nCan fail with: 1001 Not found.\n\nExample (The bells' synth parameters): {\"strip\":\"bells\",\"slot\":0}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a bus id or \"master\"."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
        }
      },
      "required": [
        "strip",
        "slot"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_readouts",
    "method": "mixer.readouts",
    "description": "Read what the instrument or effect in a slot shows: its meters and positions, now.\n\nSome devices show values that nobody sets: the Compressor's gain reduction, the Looper's place in its loop and the loop's length, the Tuner's note, cents and frequency. A Faust module gets one for every `hbargraph` or `vbargraph` it declares (a `[unit:dB]` in the label becomes the unit). Read it a few times a second to draw a meter. A device with nothing to show, and an empty slot, give an empty list. Plugins (AU, VST3, CLAP) have none.\n\nCan fail with: 1001 Not found.\n\nExample (The bells' synth shows nothing): {\"strip\":\"bells\",\"slot\":0}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a bus id or \"master\"."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
        }
      },
      "required": [
        "strip",
        "slot"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_setParameter",
    "method": "mixer.setParameter",
    "description": "Set a parameter of the instrument or effect in a slot.\n\nThe value is kept with the project and set again when the slot reloads. An automation lane for the same parameter overrides it while automation is on.\n\nCan fail with: 1001 Not found.\n\nExample (Brighten the bells): {\"strip\":\"bells\",\"slot\":0,\"id\":\"tone\",\"value\":0.8}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a bus id or \"master\"."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
        },
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The parameter's id, from mixer.parameters."
        },
        "value": {
          "type": "number",
          "description": "The new value, in the parameter's range."
        }
      },
      "required": [
        "strip",
        "slot",
        "id",
        "value"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_resetParameters",
    "method": "mixer.resetParameters",
    "description": "Put every parameter of the instrument or effect in a slot back to its default.\n\nAll of the device's parameters return to the values it starts with, as one undo step. Automation lanes and pinned controls stay; a lane still overrides its parameter while automation is on. Returns the parameters as they now stand.\n\nCan fail with: 1001 Not found.\n\nExample (Start the bells' synth over): {\"strip\":\"bells\",\"slot\":0}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a bus id or \"master\"."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
        }
      },
      "required": [
        "strip",
        "slot"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_varyParameters",
    "method": "mixer.varyParameters",
    "description": "Move the knobs of the instrument or effect in a slot a random way from where they are.\n\nEach parameter moves by at most amount of its knob's travel, up or down, as one undo step: a small amount gives a variation of the sound, 1 a new one. Left alone: parameters that pick one of a few things (switches and lists), and the ones that set how loud the device is or how much of it is heard (volume, level, gain, output, mix), so the level never jumps. With a seed the same call moves them the same way. Returns how many moved and the parameters as they now stand.\n\nCan fail with: 1001 Not found.\n\nExample (A variation of the bells' synth): {\"strip\":\"bells\",\"slot\":0,\"amount\":0.2,\"seed\":7}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a bus id or \"master\"."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
        },
        "amount": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "description": "How far a knob may move, as a part of its travel. Default 0.15."
        },
        "seed": {
          "type": "integer",
          "minimum": 0,
          "maximum": 4294967295,
          "description": "Give one to get the same moves again; left out, every call differs."
        }
      },
      "required": [
        "strip",
        "slot"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_presets",
    "method": "mixer.presets",
    "description": "List the presets of the sound module in a slot.\n\nPresets are named sets of parameter values for a Faust or WebAssembly module. A module brings its own in a NAME.presets.json file beside it, and people save more with mixer.savePreset. A slot that holds something else (a built-in, a plugin, an empty slot) has none, and canSave is false for it. Sorted by name; a saved preset hides a module's preset of the same name.\n\nCan fail with: 1001 Not found.\n\nExample (A built-in synth has no presets): {\"strip\":\"bells\",\"slot\":0}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a bus id or \"master\"."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
        }
      },
      "required": [
        "strip",
        "slot"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_applyPreset",
    "method": "mixer.applyPreset",
    "description": "Set a slot's parameters from one of its presets.\n\nEvery parameter the preset names is set, and every other parameter of the module goes back to where the module starts, so a preset always gives the same sound. Values the module does not have are skipped. The whole change is one undo step. Read the new values with mixer.parameters. It can be called straight after slots.set, while the module is still loading: the values are kept with the slot and are there when the module arrives (`set` then counts the values kept). With amount under 1 the knobs go only part of the way, which makes a sound between the one you have and the preset; set then counts every parameter that was placed.\n\nCan fail with: 1001 Not found.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a bus id or \"master\"."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
        },
        "name": {
          "type": "string",
          "minLength": 1,
          "maxLength": 80,
          "description": "The preset's name, from mixer.presets."
        },
        "amount": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "description": "How far to go, 0 to 1. Left out or 1: the preset itself. Less: every knob moves that part of its travel from where it is towards the preset (0.5 is halfway between the two sounds), and switches and lists change over from a half up."
        }
      },
      "required": [
        "strip",
        "slot",
        "name"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_stepPreset",
    "method": "mixer.stepPreset",
    "description": "Move a slot to the next or the previous of its presets.\n\nApplies the preset after the one the sound is on (see `current` in mixer.presets), or the one before it with by -1, going round at the ends of the list. With the knobs somewhere of their own it starts at the first preset, or at the last with by -1. One undo step, like mixer.applyPreset. Made for a button on a controller or a key: stepping through the presets of a sound while it plays. A slot without presets is not found.\n\nCan fail with: 1001 Not found.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a bus id or \"master\"."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
        },
        "by": {
          "type": "integer",
          "minimum": -64,
          "maximum": 64,
          "description": "1 or left out: the next preset. -1: the previous one. Larger numbers skip that many."
        }
      },
      "required": [
        "strip",
        "slot"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_savePreset",
    "method": "mixer.savePreset",
    "description": "Save a slot's parameter values as a preset.\n\nWrites the current value of every parameter to a file in the presets folder of this computer (~/.signalbox/presets/MODULE/NAME.json), where every project finds it. Saving under a name that exists replaces that preset; a module's own presets are never changed, a saved one of the same name is shown instead. The name is also the file's name, so it cannot hold / \\ : * ? \" < > |.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1003 Capability unavailable; 1006 Failed.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a bus id or \"master\"."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
        },
        "name": {
          "type": "string",
          "minLength": 1,
          "maxLength": 80,
          "description": "What to call the preset."
        }
      },
      "required": [
        "strip",
        "slot",
        "name"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_removePreset",
    "method": "mixer.removePreset",
    "description": "Remove a preset someone saved.\n\nMoves the preset's file to ~/.signalbox/removed, so a slip can be undone by moving it back. Presets that came with a module stay; if a saved preset was hiding one of those, the module's own shows again.\n\nCan fail with: 1001 Not found; 1004 Invalid value.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a bus id or \"master\"."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot: 0 (instrument) and up on tracks, 0 and up on buses."
        },
        "name": {
          "type": "string",
          "minLength": 1,
          "maxLength": 80,
          "description": "The preset's name, from mixer.presets."
        }
      },
      "required": [
        "strip",
        "slot",
        "name"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "export_start",
    "method": "export.start",
    "description": "Render the project to audio files: the mix, and optionally stems and chosen groups.\n\nRendering happens offline, in the background, faster than real time, while you keep playing. It renders a copy of the project as it is when you call. export.progress reports progress and the files when it is done. Only from programs on this computer.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1007 Only from this computer; 1010 Show-safe mode is on.\n\nExample (Export the mix and stems): {\"folder\":\"{tmp}/bounce\",\"stems\":true,\"endSeconds\":1}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "folder": {
          "type": "string",
          "minLength": 1,
          "maxLength": 4096,
          "description": "Where the files go; created if needed."
        },
        "name": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "File name for the mix, without extension. Default \"mix\". Stems are named after it and the track or group."
        },
        "format": {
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
        "mix": {
          "type": "boolean",
          "description": "Write the mix outputs (mixer.setMixTarget, default out:1-2). Default true."
        },
        "stems": {
          "type": "boolean",
          "description": "Write one file per track and group, lined up with the mix. A group that is the only thing reaching the mix outputs is the mix, so it gets no stem. Default false."
        },
        "groups": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A group id: \"main\", g1, g2, ... (b1.. for buses of old projects). \"master\" names the main group."
          },
          "maxItems": 128,
          "description": "Groups to bounce, one file each, with or without stems."
        },
        "startSeconds": {
          "type": "number",
          "minimum": 0,
          "description": "Where to start. Default 0."
        },
        "endSeconds": {
          "type": "number",
          "minimum": 0,
          "description": "Where to stop. Default: the end of the last clip plus the tail."
        },
        "tailSeconds": {
          "type": "number",
          "minimum": 0,
          "maximum": 60,
          "description": "Extra time after the last clip, for reverb and delay tails. Default 2."
        },
        "normalize": {
          "type": "number",
          "minimum": -60,
          "maximum": 0,
          "description": "Peak for the mix in dBFS, 0 or lower (-1 is usual). One gain is worked out from the mix and used for every file, so stems still add up to it; the result's gainDb says what it was. Leave out to write the levels as they are."
        },
        "loudness": {
          "type": "number",
          "minimum": -40,
          "maximum": -5,
          "description": "Integrated loudness for the mix in LUFS (-14 suits most streaming services, -16 podcasts, -23 broadcast). The mix is measured whole (ITU-R BS.1770) and one gain is used for every file, held back where it would lift the mix's highest sample over -1 dBFS, or over `normalize` when that is given too; the result's gainDb says what it was and lufs where the mix ended up. Leave out to write the levels as they are."
        }
      },
      "required": [
        "folder"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "export_measure",
    "method": "export.measure",
    "description": "Render the mix and say how loud it is, without writing a file.\n\nHow loud is the song? The project is rendered offline, in the background, as `export.start` renders it, the mix is measured whole and nothing is kept: when it has finished, `export.get` (and the last `export.progress` event) has `lufs`, the integrated loudness, and `peakDb`, the highest sample, with no `files`. Streaming services play music at about -14 LUFS and turn louder songs down, so a mix far under that has room and one far over it gains nothing. `export.start` reports the same two numbers for the file it writes, and its `loudness` sets the level by them. One job at a time: refused while an export, a measurement or a listen for levels is running. `export.cancel` stops it.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Measure the first second): {\"endSeconds\":1}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "startSeconds": {
          "type": "number",
          "minimum": 0,
          "description": "Where to start. Default 0."
        },
        "endSeconds": {
          "type": "number",
          "minimum": 0,
          "description": "Where to stop. Default: the end of the last clip plus the tail."
        },
        "tailSeconds": {
          "type": "number",
          "minimum": 0,
          "maximum": 60,
          "description": "Extra time after the last clip, for reverb and delay tails. Default 2."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "export_get",
    "method": "export.get",
    "description": "Get the progress of the current or last export.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "export_cancel",
    "method": "export.cancel",
    "description": "Stop the export that is running. Nothing is written.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "project_history",
    "method": "project.history",
    "description": "List the undo history.\n\nEvery edit made through the app, the API or a script is a named step. Opening or starting a project empties the history.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_undo",
    "method": "project.undo",
    "description": "Undo the last step, or several.\n\nTakes back the newest steps of the history. Returns the history afterwards with `done`, the number of steps undone (0 when there was nothing to undo).\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "steps": {
          "type": "integer",
          "minimum": 1,
          "maximum": 200,
          "default": 1,
          "description": "How many steps. More than there are does them all."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_redo",
    "method": "project.redo",
    "description": "Redo what was undone, one step or several.\n\nReturns the history afterwards with `done`, the number of steps redone. A new edit after an undo empties the redo list.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "steps": {
          "type": "integer",
          "minimum": 1,
          "maximum": 200,
          "default": 1,
          "description": "How many steps. More than there are does them all."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_insertTime",
    "method": "project.insertTime",
    "description": "Open a gap in the whole arrangement: everything from a moment on moves later.\n\nMakes room for a new section. Times are seconds from the start of the timeline, so tracks on different clocks move together. A clip that an edge of the edit falls inside is cut there first. What moves: clips on every track, automation on every track and group, markers, the points and cues of signal tracks that do not loop, chords, key changes and the loop. Tempo and meter changes stay where they are, so with tempo changes after the edit a clip counted in beats can last a different time than before. One undo step. Automation holds its value across the gap, and a loop that the moment falls inside grows by the length.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Two seconds of room after the first second): {\"at\":1,\"length\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "at": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "Where the gap opens."
        },
        "length": {
          "type": "number",
          "exclusiveMinimum": 0,
          "maximum": 1000000,
          "description": "How long the gap is, in seconds."
        }
      },
      "required": [
        "at",
        "length"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_deleteTime",
    "method": "project.deleteTime",
    "description": "Cut a stretch of time out of the whole arrangement and close the gap.\n\nRemoves a section. Times are seconds from the start of the timeline, so tracks on different clocks move together. A clip that an edge of the edit falls inside is cut there first. What moves: clips on every track, automation on every track and group, markers, the points and cues of signal tracks that do not loop, chords, key changes and the loop. Tempo and meter changes stay where they are, so with tempo changes after the edit a clip counted in beats can last a different time than before. One undo step. Clips, points, chords and key changes inside the stretch go, and so do markers inside it, with the cues that start at them. The chord and key that held at the end of the stretch hold from the cut on. A loop that lay inside the stretch is switched off.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Take out the second second): {\"from\":1,\"to\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "from": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "Where the stretch starts."
        },
        "to": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "Where it ends. After from."
        }
      },
      "required": [
        "from",
        "to"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_duplicateTime",
    "method": "project.duplicateTime",
    "description": "Repeat a stretch of time right after itself, on every track.\n\nPlays a section twice. Everything after the stretch moves later by its length, then the stretch is copied into the room: clips (with ids of their own; linked clips stay linked), automation, signal points, chords and key changes. Markers are not copied, and a loop around the stretch stays on the original. Times are seconds from the start of the timeline, so tracks on different clocks move together. A clip that an edge of the edit falls inside is cut there first. What moves: clips on every track, automation on every track and group, markers, the points and cues of signal tracks that do not loop, chords, key changes and the loop. Tempo and meter changes stay where they are, so with tempo changes after the edit a clip counted in beats can last a different time than before. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The first two seconds twice): {\"from\":0,\"to\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "from": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "Where the stretch starts."
        },
        "to": {
          "type": "number",
          "minimum": 0,
          "maximum": 1000000,
          "description": "Where it ends. After from."
        }
      },
      "required": [
        "from",
        "to"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_transpose",
    "method": "project.transpose",
    "description": "Move the whole song to another key.\n\nEvery clock's key, key changes and chords move by `semitones`, and so do the notes of every MIDI clip on the tracks that play pitches: MIDI tracks with no drum rack in their slots. Name `tracks` to choose the tracks yourself. A pattern clip written in steps of the key (`s1 s3 s5`) follows the key; any other pattern clip becomes plain notes. A note that would leave the 128 MIDI notes stays where it is. Audio clips do not change. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Up a whole tone): {\"semitones\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "semitones": {
          "type": "integer",
          "minimum": -24,
          "maximum": 24,
          "description": "How far to move, up (positive) or down. Not 0."
        },
        "tracks": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track's id, such as \"drums\"."
          },
          "maxItems": 1024,
          "description": "Move the notes on these tracks only. Default: every MIDI track without a drum rack."
        }
      },
      "required": [
        "semitones"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_humanize",
    "method": "project.humanize",
    "description": "Loosen the timing and velocities of every part, so a sketch sounds less like a machine.\n\nParts written from the chords or drawn on the grid start exactly on time at the same few velocities. This moves the start of every note in every MIDI clip up to `timing` quarters early or late and its velocity up to `velocity` up or down, by chance, as `clips.humanize` does for one clip. Each clip gets its own chances, so parts written alike do not stay locked together; the same `seed` on the same song gives the same result. Linked clips share their notes, so one of each link is changed and the others follow; clips written as a pattern stay as written; audio clips do not change. Name `tracks` to loosen only some. One undo step; with no notes to change it returns zeros and takes none.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "timing": {
          "type": "number",
          "minimum": 0,
          "maximum": 0.25,
          "default": 0.02,
          "description": "The furthest a start moves, in quarters, either way. 0.02 is about ten milliseconds at 120 bpm."
        },
        "velocity": {
          "type": "number",
          "minimum": 0,
          "maximum": 0.5,
          "default": 0.08,
          "description": "The furthest a velocity moves, either way."
        },
        "seed": {
          "type": "integer",
          "minimum": 0,
          "maximum": 4294967295,
          "default": 1,
          "description": "A number that fixes the chance: the same seed on the same notes gives the same result."
        },
        "tracks": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track's id, such as \"drums\"."
          },
          "maxItems": 1024,
          "description": "Loosen the clips on these tracks only. Default: every track."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_swing",
    "method": "project.swing",
    "description": "Give every MIDI track the same swing, or make the whole song straight again.\n\nSwing only sounds right when the parts agree on it. This sets the swing of every MIDI and trigger track at once, as `tracks.update {swing, swingGrid}` does for one: every second step of `grid` quarters (0.5 eighths, 0.25 sixteenths) plays `swing` of a step late. 0 is straight, a third is triplet swing, 0.75 the most. Swing changes how the notes play, not the notes, so it can be changed or taken off again at any time. Name `tracks` to set only some (of any kind). One undo step; `tracks` in the result is how many changed, and when all were there already it is 0 and no undo step is taken.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A light swing on every track): {\"swing\":0.25}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "swing": {
          "type": "number",
          "minimum": 0,
          "maximum": 0.75,
          "description": "How late every second step plays, as a share of a step. 0 is straight."
        },
        "grid": {
          "type": "number",
          "enum": [
            0.5,
            0.25
          ],
          "default": 0.5,
          "description": "The step, in quarters: 0.5 for eighths, 0.25 for sixteenths."
        },
        "tracks": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track's id, such as \"drums\"."
          },
          "maxItems": 1024,
          "description": "Set the swing on these tracks only. Default: every MIDI and trigger track."
        }
      },
      "required": [
        "swing"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_get",
    "method": "project.get",
    "description": "Read the project: where it is saved, whether it has unsaved changes, and optionally the whole project document.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "document": {
          "type": "boolean",
          "description": "True to include the full project document (the same JSON as project.json on disk). Default false."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "project_describe",
    "method": "project.describe",
    "description": "Describe the whole project in a few lines of text.\n\nThe first call for a script or an agent that has just connected and needs to know what it is looking at. `text` says, in plain lines: each clock with its tempo, meter and key; each track with its id, kind, instrument, effects and how many clips it holds; the song's sections on the first clock with their bars, chords and the tracks that play in each (as `markers.outline` gives them); and how long the song is. The numbers beside it are the counts and the length, for a quick check without reading the text. Read-only; it never changes anything. For the details behind a line use `tracks.get`, `clocks.get`, `markers.outline` and `clocks.chordNumerals`.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_review",
    "method": "project.review",
    "description": "List what stands out in the project: silent parts, missing key or chords, notes outside the key.\n\nA second pair of ears for a script or an agent between edits. Each finding has a `kind`, a line of `text`, the ids it is about and the `method` that usually deals with it (null when there is none): `noInstrument` (a track has notes and nothing in its first slot), `mutedTrack` (a muted track holds clips), `emptyTracks` (tracks without clips beside tracks with them), `sameSound` (three or more tracks with notes still play the instrument every new track starts with; `tracks` names them and `tracks.instrumentsByName` gives each one that fits its name), `noKey` and `noChords` (a clock's pitched parts play and it has no key, or no chord, written), `outOfKey` (a pitched track spends a fifth or more of its notes' time outside the clock's key; `percent` says how much; not reported on clocks with key changes), `noBass` and `lowClash` (on a clock with three or more pitched parts, none of them plays mostly below C3, or two or more do; `tracks` names the ones that crowd the low end and `clips.foldNotes` moves one up), `noTune` (a clock with chords and three or more pitched parts has no part above the bass that moves one note at a time, and no audio clip that might be the singer; `clips.fromChords` with the part `melody` sketches one), `flatDynamics` (a track's sixteen or more notes, outside clips written as a pattern, all have one velocity; `clips.humanize` or `clips.setVelocities` gives them life), `noSections` (eight bars or more and no marker; `markers.fromClips` finds the sections where the tracks change and `markers.writeForm` writes them from text), `emptySection` (nothing plays in a section that is not the last) and `sameThroughout` (three or more sections with the same two or more tracks playing in each), which `markers.arrangeByName` deals with when a section is called Intro, Verse, Bridge, Outro or the like, and `markers.breakDown` section by section otherwise. `noFills` names a drum `track` that plays straight into two or more sections with no fill before any of them (no short clip ending on a marker, no beat with a fill written in); `markers.fillBefore` writes them. `abruptEnd` says a song of eight bars or more stops with two or more tracks playing to the last moment and nothing closing it (no clip named Ending, no fade to silence, no tempo change); `clips.addEnding` writes a held last chord, `markers.fadeOutEnding` a repeat that fades and `clocks.slowEnding` slows into the end. `abruptStart` says a song of sixteen bars or more with two or more sections opens with every part it has, three or more, and its first section is not called an intro; `markers.addIntro` puts the opening bars before it with the drums and the bass resting. `sameVerses` names the `marker` of a later section called Verse whose pitched parts play note for note what the first Verse plays; `markers.varyByName` turns its chords and sets the verses and the last chorus apart. `sameChords` names the `marker` of the first section called Chorus (or Refrain, or Hook) when it has, bar for bar, the chords of the first Verse and those chords move; `markers.setChords` gives that section a progression of its own and moves its parts onto it. `noBridge` says a song in a key has two or more sections called Verse and two or more called Chorus (or Refrain, or Hook) and none called a bridge, middle, break, solo, interlude or instrumental; it names the `marker` of the last chorus, and `markers.addBridge` puts a bridge before it. `evenSections` says three or more sections play equally hard although their names tell a verse or an intro from a chorus; `markers.dynamicsByName` sets them by name. `evenFaders` and `allCentre` say the mix has not been started: four or more tracks have clips and every fader is at one level, or every pan is in the middle; `tracks.roughLevels` and `tracks.spreadPans` give a first balance and a first stereo picture. `mixOver` says the mix went over full scale the last time it played: the mix meter's highest true peak since its reset (`peak`, dBTP, as `mixer.loudness` reports it) is above 0, so an export would clip; `tracks.levelByListening` sets the faders with room at the top, and `mixer.resetMeters` or a new project clears the reading. It is the one finding that depends on the song having been played. `beatOffMeter` names a drum `track` and the first `clip` on it that plays a stock beat counted another way than its bar (a beat in four in a bar of 6/8 or 3/4, the Waltz in a bar of four), which happens when a clock's meter is changed under a song; `clips.setPattern` writes a beat that fits (Waltz for 3/4, Five four for 5/4, Six eight for 6/8, Seven eight for 7/8, Slow blues for 12/8). `text` is the findings as a list, or \"Nothing stands out.\". They are things to look at, not errors: a blues is out of its key on purpose. Read-only; it never changes anything. See `project.describe` for what the project holds.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_finish",
    "method": "project.finish",
    "description": "Give a sketched song its finishing touches in one step.\n\nDoes what `project.review` would send a script to do, for the findings that have one plain answer, as a single undo step (\"Finishing touches\"). In this order, and each only when it is still to do: three or more parts that still play the instrument a new track starts with (`sameSound`) get instruments by their tracks' names (`tracks.instrumentsByName`, step `sounds`); when three or more tracks have clips and no track has an effect yet, the tracks whose names ask for one get a first effect chain (`tracks.effectsByName`, step `effects`); the verses and the last chorus are set apart (`markers.varyByName`); when the drums play straight into every section (`noFills`) a fill is written before each section and a crash where the drums start one (`markers.fillBefore`, `markers.crash`); a song that just stops (`abruptEnd`) gets a held last chord of two bars (`clips.addEnding`); the sections are levelled by their names (`markers.dynamicsByName`); and a mix nobody has started gets a first stereo picture and a first balance (`allCentre`: `tracks.spreadPans`; `evenFaders`: `tracks.roughLevels`). `steps` lists what was done, each with the method it stands for and a `count` (changes, clips, notes or tracks, as that method counts them); it is empty, and no undo step is taken, when there was nothing to do, so a second call changes nothing. `findings` and `text` are the review afterwards: what is left is for a person to decide (a tune to write, an empty track, notes that are all hit equally hard). It goes by names, notes and settings, not by listening. With `listen` the last step, the levels, is done by ear when it is needed: the other steps are made first, then `tracks.levelByListening` starts and `listening` is true; its faders arrive when the render ends, as an undo step of their own (\"Levels by listening\"), so `findings` may still name `evenFaders` until then. Without it, or while an export or another listen runs, the levels are the rough ones by name.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "listen": {
          "type": "boolean",
          "description": "Set the levels by ear instead of by name: `tracks.levelByListening` starts when the other steps are in. Default false."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_fromChart",
    "method": "project.fromChart",
    "description": "Sketch a whole song from a chord chart, on the tracks that are there.\n\nOne call from a chart to something to listen to, as a single undo step (\"Song from a chart\"). The chart is written from the start of the clock with a marker for each section it names (`clocks.writeChart`: rows of chords, four bars to a line or with bar lines, and lines such as `Verse:` between them); every track gets a part from the chords, picked by the track's name, the drum track a beat (`clips.partsFromChords`); the parts sit out by section name, so the intro and the verses are thinner than the choruses (`markers.arrangeByName`); and the song gets its finishing touches (`project.finish`). `markers` are the sections, `parts` says which part each track got, `steps` what the finishing touches did, and `findings` and `text` are the review of the result: what is left is for a person, as a rule the tune. A first line such as `A Minor, 90 BPM, 3/4` (what `clocks.chordChart` writes at the top) sets the clock's key, tempo and meter as part of the same step, each only when the line gives it; without one, set the tempo and the key first (`clocks.setKey`; a chart written in Roman numerals needs a key). It is for a project whose tracks are still empty, such as a template just opened: refused when a track on the clock already has a clip, when no track there holds MIDI, or when the chart cannot be read. With `listen` the last step, the levels, is done by ear when it is needed: the other steps are made first, then `tracks.levelByListening` starts and `listening` is true; its faders arrive when the render ends, as an undo step of their own (\"Levels by listening\"), so `findings` may still name `evenFaders` until then. Without it, or while an export or another listen runs, the levels are the rough ones by name. With `band` an empty project needs no tracks of its own: when fewer than three tracks on the clock hold MIDI, Drums, Bass, Piano, Strings and Lead are added first (see the parameter) and `added` names them; undoing the song takes them away again. A chart whose first line gives no key, on a clock that has none, gets the key its chords point to (`clocks.keyFromChords`) before the parts are written.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The band template plays a song of six sections): {\"text\":\"Intro:\\nG | C\\nVerse:\\nG | Em | C | D\\nChorus:\\nC | D | G | Em\\nVerse:\\nG | Em | C | D\\nChorus:\\nC | D | G | Em\\nOutro:\\nC | G\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "text": {
          "type": "string",
          "minLength": 1,
          "maxLength": 20000,
          "description": "The chart, a row or a section name per line. A first line with the key, the tempo in BPM and the meter is honoured."
        },
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock whose chords to write. Default: the first clock."
        },
        "listen": {
          "type": "boolean",
          "description": "Set the levels by ear instead of by name: `tracks.levelByListening` starts when the other steps are in. Default false."
        },
        "band": {
          "type": "boolean",
          "description": "Bring the players too: when fewer than three tracks on the clock hold MIDI clips, tracks named Drums, Bass, Piano, Strings and Lead are added (those no track is named for already) and given instruments by name (`tracks.instrumentsByName`) and, where a name asks for one, a first effect chain (`tracks.effectsByName`; `effects` lists them), all inside the same undo step. With three or more such tracks nothing is added. Default false."
        },
        "style": {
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
      },
      "required": [
        "text"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_stockChart",
    "method": "project.stockChart",
    "description": "A chord chart to start a song from, in a style and a key.\n\nFor the blank page: a chart with a progression the style is known for, ready to hand to `project.fromChart` (with the same `style`, and `band: true` on a new project) or `clocks.writeChart`. The first line gives the key, a tempo that suits the style and the meter (4/4, 3/4 for `waltz`, 6/8 for `sixeight`, 12/8 for `twelveeight`, 5/4 for `fivefour`, 7/8 for `seveneight`); then come Intro (four bars), Verse, Chorus, Verse, Chorus (eight bars each) and a two-bar Outro on the home chord. With `bridge` an eight-bar Bridge (vi IV ii V, or VI VII iv V in a minor key) and a third Chorus come before the Outro, as the app's Sketch a song from scratch has it; the twelve-bar blues styles have no bridge. `rock` is I V vi IV with a chorus on IV I V V, `ballad` I vi IV V, `reggae` I IV I V, `bossa` and `swing` turn through seventh chords (I vi7 ii7 V7), `motown` is I vi IV V, `shuffle` is a twelve-bar blues on seventh chords (so its verses and choruses are twelve bars), and `disco`, `house`, `hiphop`, `funk`, `reggaeton` and `trap` are in a minor key. `waltz` is I vi IV V in 3/4. `sixeight` is I iii IV V in 6/8. `twelveeight` is a slow twelve-bar blues in 12/8. `fivefour` is a minor vamp in 5/4 (i v7 i v7). `seveneight` is I IV V IV in 7/8. Each style has three progressions: `variation` 0 (the default) is the one named here, 1 and 2 are others in the same key, tempo and meter, and a number past the last starts over. Nothing in the project changes: the call only returns text, to use as it is or to edit first. The app has this on the timeline's menu of a project without clips as Sketch a song from scratch, which writes the chart in the key the clock has (or the style's own) and sketches the song from it; asking for the same feel again (after an undo) brings the style's next progression.\n\nCan fail with: 1004 Invalid value.\n\nExample (A bossa nova in D): {\"style\":\"bossa\",\"root\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "style": {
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
          "default": "rock",
          "description": "The style whose progression and tempo to use. Default `rock`."
        },
        "root": {
          "type": "integer",
          "minimum": 0,
          "maximum": 11,
          "description": "The key's first note, 0 (C) to 11 (B). Left out: C for a style in a major key, A for one in a minor key."
        },
        "variation": {
          "type": "integer",
          "minimum": 0,
          "default": 0,
          "description": "Which of the style's progressions, counted from 0. Past the last (`variations` in the result) it wraps."
        },
        "bridge": {
          "type": "boolean",
          "default": false,
          "description": "Add a Bridge and a third Chorus before the Outro; a twelve-bar blues (shuffle, twelveeight) gets a Solo over the verse's bars in the bridge's place. Default false."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_styles",
    "method": "project.styles",
    "description": "The song styles, with what each one plays.\n\nLists the styles that `project.fromChart`, `clips.partsFromChords`, `project.restyle`, `project.stockChart` and `markers.addBridge` take, in the order of the app's menus. Each row names the stock drum beat the style plays (`beat`), the part the chord player gets (`chords`) and the bass (`bass`), whether its eighths swing, how many beats its bar has (`beats`: 3 only fits a clock in 3/4, 5 only 5/4, 6 only 6/8, 7 only 7/8, 12 only 12/8, and 4 fits any other bar), and what the style's stock chart starts with: the tempo (`bpm`), the meter and whether it is in a minor key, with the number of progressions `project.stockChart` has for it (`charts`). Nothing in the project is read or changed.\n\nCan fail with: 1004 Invalid value.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_restyle",
    "method": "project.restyle",
    "description": "Play a song that already exists in another style: the beat, the chords and the bass are written again where they stand.\n\nA song sketched as a rock song can be heard as a swing tune or a bossa nova without starting over. On the clock's tracks, every drum clip named for a stock beat a style uses (Backbeat, Half-time, Disco, One drop, Bossa nova, Ride swing, Four on the floor, Boom bap, Shuffle, Motown, Funk, Dembow, Trap and the beats of the styles in three, 6/8 and 12/8) gets the new style's beat, every clip named Chords gets the style's chord part and every clip named Bass line its bass, each from the chords under it and in its own place, so the sections, the rests and the clips' lengths stay as they are. A drum clip that was thinned to its kick and snare, or had its hats moved to the ride, is thinned or moved the same way again. Everything else is left: the tune, a strum, an arpeggio, fills, crashes, and pitched clips that are looped, linked or written as a pattern. Notes changed by hand in a clip named Chords or Bass line are replaced, and so are their dynamics (`markers.dynamicsByName` puts those back). Going to `swing` or `shuffle` gives the clock's pitched MIDI tracks that play straight swung eighths, a third of the way; leaving them for a straight style straightens the tracks swung that way (those tracks then send `track.changed` as well). With `tempo` the clock also takes the tempo the style's stock chart has (72 for a ballad, 140 for a trap beat; `project.styles` lists them), when the clock keeps one tempo of its own: a clock with tempo changes, a link or an outside sync keeps its tempo. The result then has `bpm`, the clock's tempo after the call, and `clocks.changed` is sent when it moved. One undo step (\"Song style\"), the tempo with it. `was` is the style the drums played before (null when no drum clip was named for a style's beat). Refused when the clock has no chords, when the style's meter is not the song's (`waltz` is for 3/4, `sixeight` for 6/8, `twelveeight` for 12/8, `fivefour` for 5/4, `seveneight` for 7/8, the rest for any other meter), when the song already plays in that style, or when it has nothing a style decides. The app has this on the timeline's menu as Play the song as.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The same song as a disco track): {\"style\":\"disco\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "style": {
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
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock whose song to change. Default: the first clock."
        },
        "tempo": {
          "type": "boolean",
          "default": false,
          "description": "Also set the clock to the tempo of the style's stock chart. Default false."
        }
      },
      "required": [
        "style"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_new",
    "method": "project.new",
    "description": "Start a new project: empty, or from a template.\n\nWith no template: one clock, one audio track, one MIDI track. With `template`, a copy of that template (see project.templates); the new project is unsaved, so the template itself is never changed. Unsaved changes in the current project are lost.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1006 Failed; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "template": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "A template's id from project.templates. Leave out for an empty project."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "project_templates",
    "method": "project.templates",
    "description": "List the project templates.\n\nThe built-in templates first, then the person's own by name. A person's template with a built-in's id stands in for it.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_saveTemplate",
    "method": "project.saveTemplate",
    "description": "Save the open project as a template.\n\nWrites a copy of the project, audio included, into the templates folder (~/.signalbox/templates). The open project stays the project it was: its folder and its unsaved state do not change. Only from programs on this computer.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\n\nCan fail with: 1006 Failed; 1007 Only from this computer.\n\nExample (Keep this setup): {\"name\":\"My band\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "name": {
          "type": "string",
          "minLength": 1,
          "maxLength": 100,
          "description": "The template's name. Letters, digits, spaces, - and _ are kept; anything else becomes _."
        },
        "replace": {
          "type": "boolean",
          "default": false,
          "description": "Overwrite a template of the same name."
        }
      },
      "required": [
        "name"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_save",
    "method": "project.save",
    "description": "Save the project to a folder on this computer.\n\nOnly from programs on this computer.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\n\nCan fail with: 1006 Failed; 1007 Only from this computer.\n\nExample (Save to a folder): {\"folder\":\"{tmp}/my-song\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "folder": {
          "type": "string",
          "minLength": 1,
          "maxLength": 4096,
          "description": "The project folder; created if needed. Holds project.json and an audio folder."
        }
      },
      "required": [
        "folder"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_open",
    "method": "project.open",
    "description": "Open a project folder, a project.json or a scene file from this computer.\n\nOnly from programs on this computer. Unsaved changes in the current project are lost.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\n\nCan fail with: 1006 Failed; 1007 Only from this computer.\n\nExample (Open a saved project): {\"path\":\"{tmp}/my-song\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "path": {
          "type": "string",
          "minLength": 1,
          "maxLength": 4096,
          "description": "The folder or file."
        }
      },
      "required": [
        "path"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "theme_list",
    "method": "theme.list",
    "description": "List the themes there are and which one is in use.\n\nBuilt-in themes first, then the user's themes folder (~/.signalbox/themes), then themes that extensions ship.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "theme_get",
    "method": "theme.get",
    "description": "Get a theme with every token filled in (the one in use when no id is given).\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (The light theme's accent colour): {\"id\":\"light\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The theme; default the one in use."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "theme_set",
    "method": "theme.set",
    "description": "Switch to a theme. The app redraws at once and remembers the choice.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Switch to the light theme): {\"id\":\"light\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The theme."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "theme_save",
    "method": "theme.save",
    "description": "Save a theme to the user's themes folder, replacing one with the same id.\n\nThe theme lists only the tokens it changes; the rest come from its base. Built-in and extension themes cannot be replaced: save under another id.\n\nCan fail with: 1004 Invalid value; 1003 Capability unavailable.\n\nExample (A dark theme with an orange accent): {\"theme\":{\"id\":\"ember\",\"name\":\"Ember\",\"colors\":{\"accent\":\"#ff7a1a\",\"controlFill\":\"#ff7a1a\"}},\"activate\":true}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "theme": {
          "type": "object",
          "required": [
            "id"
          ],
          "description": "The theme, as in a theme file.",
          "properties": {
            "id": {
              "type": "string",
              "minLength": 1,
              "maxLength": 64,
              "description": "Lower-case letters, digits and dashes."
            },
            "name": {
              "type": "string"
            },
            "base": {
              "type": "string",
              "description": "The theme it starts from (default dark)."
            },
            "dark": {
              "type": "boolean"
            },
            "author": {
              "type": "string"
            },
            "description": {
              "type": "string"
            },
            "colors": {
              "type": "object"
            },
            "fonts": {
              "type": "object"
            },
            "metrics": {
              "type": "object"
            }
          }
        },
        "activate": {
          "type": "boolean",
          "description": "Also switch to it."
        }
      },
      "required": [
        "theme"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "theme_remove",
    "method": "theme.remove",
    "description": "Remove a theme from the user's themes folder.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Remove a saved theme): {\"id\":\"ember\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The theme."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "theme_tokens",
    "method": "theme.tokens",
    "description": "List every token a theme can set, with its default and what it colours or sizes.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "theme_check",
    "method": "theme.check",
    "description": "Check a theme without saving it.\n\nExample (A misspelt token): {\"theme\":{\"id\":\"oops\",\"colors\":{\"acent\":\"#ff0000\"}}}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "theme": {
          "type": "object",
          "description": "The theme, as in a theme file."
        }
      },
      "required": [
        "theme"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "layout_list",
    "method": "layout.list",
    "description": "List the window layouts there are and which one is in use.\n\nBuilt-in layouts first, then the user's layouts folder (~/.signalbox/layouts), then layouts that extensions ship. modified is true when the layout in use has been changed since it was picked.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "layout_get",
    "method": "layout.get",
    "description": "Get a layout with every region and track setting filled in (the one in use, with its changes, when no id is given).\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Where the mixer starts): {\"id\":\"default\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The layout; default the one in use."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "layout_set",
    "method": "layout.set",
    "description": "Switch to a layout. The window rearranges at once and remembers it.\n\nLayouts don't change the project, so this works in show-safe mode too.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Switch to tracks with their headers on the right): {\"id\":\"headers-right\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The layout."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "layout_save",
    "method": "layout.save",
    "description": "Save a layout to the user's layouts folder, replacing one with the same id.\n\nRegions and track settings a layout leaves out get their defaults. Built-in and extension layouts cannot be replaced: save under another id.\n\nCan fail with: 1004 Invalid value; 1003 Capability unavailable.\n\nExample (The mixer in the right rail): {\"layout\":{\"id\":\"mix-right\",\"name\":\"Mix on the right\",\"regions\":{\"right\":{\"open\":true,\"size\":520,\"views\":[\"mix\"],\"active\":\"mix\"}}},\"activate\":true}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "layout": {
          "type": "object",
          "description": "The layout, as in a layout file."
        },
        "activate": {
          "type": "boolean",
          "description": "Also switch to it."
        }
      },
      "required": [
        "layout"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "layout_remove",
    "method": "layout.remove",
    "description": "Remove a layout from the user's layouts folder.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Remove a saved layout): {\"id\":\"mine\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The layout."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "layout_check",
    "method": "layout.check",
    "description": "Check a layout without saving it.\n\nExample (A header on the wrong side): {\"layout\":{\"id\":\"oops\",\"tracks\":{\"header\":\"top\"}}}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "layout": {
          "type": "object",
          "description": "The layout, as in a layout file."
        }
      },
      "required": [
        "layout"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "extensions_list",
    "method": "extensions.list",
    "description": "List installed extensions and whether each is running.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "extensions_install",
    "method": "extensions.install",
    "description": "Install an extension from a folder on this computer and start it.\n\nSignalbox keeps a reference to the folder (it does not copy it), checks the manifest, starts the extension in its own process with a token limited to the permissions the manifest asks for, and restarts it if it exits. Installing an id that is already installed replaces it. Only from programs on this computer.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1008 Invalid extension; 1007 Only from this computer; 1010 Show-safe mode is on.\n\nExample (Install the step sequencer): {\"path\":\"{repo}/extensions/step-sequencer\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "path": {
          "type": "string",
          "minLength": 1,
          "maxLength": 4096,
          "description": "The extension's folder, holding signalbox-extension.json."
        }
      },
      "required": [
        "path"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "extensions_uninstall",
    "method": "extensions.uninstall",
    "description": "Stop and forget an extension. Its folder is left alone.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Uninstall the step sequencer): {\"extension\":\"org.signalbox.step-sequencer\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "extension": {
          "type": "string",
          "minLength": 3,
          "maxLength": 128,
          "description": "The extension's id."
        }
      },
      "required": [
        "extension"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "extensions_setEnabled",
    "method": "extensions.setEnabled",
    "description": "Start or stop an extension, and remember the choice.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Disable the step sequencer): {\"extension\":\"org.signalbox.step-sequencer\",\"enabled\":false}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "extension": {
          "type": "string",
          "minLength": 3,
          "maxLength": 128,
          "description": "The extension's id."
        },
        "enabled": {
          "type": "boolean",
          "description": "True to run it."
        }
      },
      "required": [
        "extension",
        "enabled"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "extensions_restart",
    "method": "extensions.restart",
    "description": "Restart an extension's process, picking up changed files.\n\nExtensions are also restarted on their own when a file in their folder changes (hot reload), and when they exit unexpectedly (with a growing delay if they keep crashing).\n\nCan fail with: 1001 Not found.\n\nExample (Restart the step sequencer): {\"extension\":\"org.signalbox.step-sequencer\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "extension": {
          "type": "string",
          "minLength": 3,
          "maxLength": 128,
          "description": "The extension's id."
        }
      },
      "required": [
        "extension"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "extensions_grant",
    "method": "extensions.grant",
    "description": "Allow the permissions an extension has asked for since it was installed.\n\nInstalling an extension allows what its manifest asks for at that moment. When a later version of the manifest asks for more, the extra permissions wait in Extension.pendingPermissions and the extension keeps running with what it had; calls that need a waiting permission fail with 1009. This allows them (all that wait, or only the ones listed) and restarts the extension. A permission the manifest stops asking for is forgotten, so asking again later waits again. It is a person's decision: a call from an extension is refused with 1009, whatever permissions it has. Only from this computer.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1009 Not permitted; 1007 Only from this computer.\n\nExample (Nothing waiting: the extension is returned as it is): {\"extension\":\"org.signalbox.step-sequencer\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "extension": {
          "type": "string",
          "minLength": 3,
          "maxLength": 128,
          "description": "The extension's id."
        },
        "permissions": {
          "type": "array",
          "items": {
            "type": "string",
            "enum": [
              "transport",
              "clocks",
              "tracks",
              "clips",
              "slots",
              "mixer",
              "export",
              "project",
              "extensions",
              "signals",
              "show",
              "theme",
              "layout",
              "samples"
            ],
            "description": "A namespace of methods an extension may call. session.* and events.* are always allowed; project includes file access only for extensions, which run on this computer."
          },
          "description": "Which waiting permissions to allow. Left out: all of them."
        }
      },
      "required": [
        "extension"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "extensions_logs",
    "method": "extensions.logs",
    "description": "Read the last lines an extension printed, and Signalbox's notes about it.\n\nSignalbox keeps the last 500 lines for each installed extension (stdout, stderr and host notes such as started, reloaded or exited), oldest first, so you can see why an extension failed without having been subscribed to extensions.log at the time. The lines are kept in memory only and start empty when Signalbox starts.\n\nCan fail with: 1001 Not found.\n\nExample (Why did the step sequencer stop?): {\"extension\":\"org.signalbox.step-sequencer\",\"lines\":20}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "extension": {
          "type": "string",
          "minLength": 3,
          "maxLength": 128,
          "description": "The extension's id."
        },
        "lines": {
          "type": "integer",
          "minimum": 1,
          "maximum": 500,
          "description": "How many of the most recent lines to return (default 100)."
        }
      },
      "required": [
        "extension"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "sync_get",
    "method": "sync.get",
    "description": "Which clocks send MIDI clock, follow MIDI clock and follow Ableton Link, and whether MIDI timecode is sent.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "sync_set",
    "method": "sync.set",
    "description": "Choose which clocks send MIDI clock, follow MIDI clock and follow Ableton Link, and set MIDI timecode out. Leave a field out to keep it.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Send clock A as MIDI clock): {\"midiClockOut\":\"a\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "midiClockOut": {
          "type": "string",
          "description": "Clock to send as MIDI clock."
        },
        "midiClockIn": {
          "type": "string",
          "description": "Clock to follow incoming MIDI clock."
        },
        "link": {
          "type": "string",
          "description": "Clock to follow Ableton Link."
        },
        "timecodeFps": {
          "type": "integer",
          "enum": [
            0,
            24,
            25,
            30
          ],
          "description": "Send MIDI timecode for the timeline at this many frames a second; 0 turns it off."
        },
        "timecodeOffsetSeconds": {
          "type": "number",
          "minimum": 0,
          "exclusiveMaximum": 86400,
          "description": "The time of day at the start of the timeline, in seconds (3600 for 01:00:00:00)."
        },
        "timecodeIn": {
          "type": "boolean",
          "description": "Follow incoming MIDI timecode with the transport."
        },
        "ltcInput": {
          "type": "integer",
          "minimum": 0,
          "maximum": 64,
          "description": "Follow timecode arriving as audio (LTC) on this hardware input, 1 for the first; 0 turns it off."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_trim",
    "method": "clips.trim",
    "description": "Trim a clip to a new start and end.\n\nPositions are quarters on the track's clock. The sound stays where it was in time: trimming the front cuts it away instead of sliding it. A start moved earlier stops at the end of the clip before it on the lane. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Keep the middle of a MIDI clip): {\"track\":\"bells\",\"clip\":\"c1\",\"start\":1,\"end\":3}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "start": {
          "type": "number",
          "minimum": 0,
          "description": "The new start, in quarters on the track's clock."
        },
        "end": {
          "type": "number",
          "minimum": 0,
          "description": "The new end, in quarters on the track's clock."
        }
      },
      "required": [
        "track",
        "clip",
        "start",
        "end"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_split",
    "method": "clips.split",
    "description": "Split a clip in two.\n\nThe left piece keeps the clip's id. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Cut a four-quarter clip in the middle): {\"track\":\"bells\",\"clip\":\"c1\",\"at\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "at": {
          "type": "number",
          "minimum": 0,
          "description": "Where to cut, in quarters on the track's clock. Must be inside the clip."
        }
      },
      "required": [
        "track",
        "clip",
        "at"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_arrange",
    "method": "clips.arrange",
    "description": "Put clips of one track in a new order.\n\nThe clips play in the order they are named, across the stretch they occupy now: the first starts where the earliest of them starts, each follows the one before, and the gaps between them stay where they were. Use it after `clips.slice` to rearrange a part bar by bar. The clips must be on one lane with no other clip of that lane among them. Automation does not move. One undo step; nothing is recorded when they are already in that order.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Swap two clips): {\"track\":\"bells\",\"clips\":[\"c2\",\"c1\"]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clips": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A clip's id, unique within the project."
          },
          "minItems": 2,
          "maxItems": 1024,
          "description": "The clips, in the order they should play."
        }
      },
      "required": [
        "track",
        "clips"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_splitAt",
    "method": "clips.splitAt",
    "description": "Split clips at moments in time, across tracks.\n\nCuts each clip at each time (seconds from the start of the timeline) that falls inside it, so clips on tracks with different clocks are cut at the same moment. Name the clips, or tracks to cut every clip on them. The left piece of each cut keeps the clip's id. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Cut a track's clips at one second): {\"at\":[1],\"tracks\":[\"bells\"]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "at": {
          "type": "array",
          "items": {
            "type": "number",
            "minimum": 0
          },
          "minItems": 1,
          "maxItems": 256,
          "description": "Where to cut, in seconds from the start of the timeline. Times outside a clip leave it alone."
        },
        "clips": {
          "type": "array",
          "items": {
            "type": "object",
            "additionalProperties": false,
            "required": [
              "track",
              "clip"
            ],
            "properties": {
              "track": {
                "type": "string",
                "minLength": 1,
                "maxLength": 64,
                "description": "A track's id, such as \"drums\"."
              },
              "clip": {
                "type": "string",
                "minLength": 1,
                "maxLength": 64,
                "description": "A clip's id, unique within the project."
              }
            }
          },
          "maxItems": 4096,
          "description": "The clips to cut."
        },
        "tracks": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track's id, such as \"drums\"."
          },
          "maxItems": 1024,
          "description": "Cut every clip on these tracks."
        }
      },
      "required": [
        "at"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_crop",
    "method": "clips.crop",
    "description": "Crop clips to a stretch of time, across tracks.\n\nTrims each clip to the part of it between two times (seconds from the start of the timeline), so clips on tracks with different clocks are cropped to the same stretch. What is left stays where it was. A clip wholly outside the stretch, or wholly inside it, is left alone. Name the clips, or tracks to crop every clip on them. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Keep the second beat of a one-bar clip): {\"from\":0.5,\"to\":1,\"tracks\":[\"drums\"]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "from": {
          "type": "number",
          "minimum": 0,
          "description": "Where the stretch starts, in seconds from the start of the timeline."
        },
        "to": {
          "type": "number",
          "minimum": 0,
          "description": "Where it ends, in seconds. After `from`."
        },
        "clips": {
          "type": "array",
          "items": {
            "type": "object",
            "additionalProperties": false,
            "required": [
              "track",
              "clip"
            ],
            "properties": {
              "track": {
                "type": "string",
                "minLength": 1,
                "maxLength": 64,
                "description": "A track's id, such as \"drums\"."
              },
              "clip": {
                "type": "string",
                "minLength": 1,
                "maxLength": 64,
                "description": "A clip's id, unique within the project."
              }
            }
          },
          "maxItems": 4096,
          "description": "The clips to crop."
        },
        "tracks": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track's id, such as \"drums\"."
          },
          "maxItems": 1024,
          "description": "Crop every clip on these tracks."
        }
      },
      "required": [
        "from",
        "to"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_clear",
    "method": "clips.clear",
    "description": "Empty a stretch of time on some tracks or on all of them, leaving a gap.\n\nClips are cut at the edges of the stretch and the pieces inside are removed. Nothing moves, so what comes after stays in time: use it to drop the drums for two bars or to make a break. It is the opposite of `clips.crop`, and unlike `project.deleteTime` it closes no gap and leaves automation, markers and chords alone. With no `tracks`, every track is cleared. One undo step; nothing is recorded when the stretch is already empty.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Take the second beat out of a one-bar clip): {\"from\":0.5,\"to\":1,\"tracks\":[\"drums\"]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "from": {
          "type": "number",
          "minimum": 0,
          "description": "Where the stretch starts, in seconds from the start of the timeline."
        },
        "to": {
          "type": "number",
          "minimum": 0,
          "description": "Where it ends, in seconds. After `from`."
        },
        "tracks": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track's id, such as \"drums\"."
          },
          "maxItems": 1024,
          "description": "Clear these tracks only. Default: every track."
        }
      },
      "required": [
        "from",
        "to"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_link",
    "method": "clips.link",
    "description": "Link clips so they share their content.\n\nLinked MIDI clips hold one set of notes, controller points and loop length between them: an edit to any of them, by any method, is an edit to all, on any track. Each keeps its own place, length, offset, name and mute. Audio clips that play the same file link too: they share their gain and gain envelope, and each keeps its own trim, fades, speed and warp markers. A link holds MIDI clips or audio clips, not both. The first clip listed gives its content to the others. If one of the clips is already linked, the rest join its link. Copies and split pieces of a linked clip stay linked; an audio clip that is reversed leaves its link. Linked clips carry the same `link` id in `state.get`. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Make the second clip a linked copy of the first): {\"clips\":[{\"track\":\"bells\",\"clip\":\"c1\"},{\"track\":\"bells\",\"clip\":\"c2\"}]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clips": {
          "type": "array",
          "items": {
            "type": "object",
            "additionalProperties": false,
            "required": [
              "track",
              "clip"
            ],
            "properties": {
              "track": {
                "type": "string",
                "minLength": 1,
                "maxLength": 64,
                "description": "A track's id, such as \"drums\"."
              },
              "clip": {
                "type": "string",
                "minLength": 1,
                "maxLength": 64,
                "description": "A clip's id, unique within the project."
              }
            }
          },
          "minItems": 2,
          "maxItems": 4096,
          "description": "Two or more MIDI clips, or two or more audio clips of one file. The first one's content becomes everyone's."
        }
      },
      "required": [
        "clips"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_unlink",
    "method": "clips.unlink",
    "description": "Unlink clips so each keeps its own content.\n\nEach listed clip leaves its link with the notes (or, for an audio clip, the gain and envelope) it has now and is edited on its own from here on. When that leaves one clip in a link, it is unlinked too. Clips that are not linked are left alone. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (A clip that is not linked is left alone): {\"clips\":[{\"track\":\"bells\",\"clip\":\"c1\"}]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clips": {
          "type": "array",
          "items": {
            "type": "object",
            "additionalProperties": false,
            "required": [
              "track",
              "clip"
            ],
            "properties": {
              "track": {
                "type": "string",
                "minLength": 1,
                "maxLength": 64,
                "description": "A track's id, such as \"drums\"."
              },
              "clip": {
                "type": "string",
                "minLength": 1,
                "maxLength": 64,
                "description": "A clip's id, unique within the project."
              }
            }
          },
          "minItems": 1,
          "maxItems": 4096,
          "description": "The clips to unlink."
        }
      },
      "required": [
        "clips"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_capture",
    "method": "clips.capture",
    "description": "Make a clip of what was just played, without having recorded it.\n\nEvery MIDI track remembers what it heard while it was not recording: its MIDI input while it is monitored, and notes played with tracks.playNote. This makes a MIDI clip of the last phrase (everything since the last silence of ten seconds, locate, or start or stop of the transport) on one track, or on every track that heard something, and forgets it. Played while the transport ran, the notes land where they sounded and the clip starts on the bar line before them. Played with the transport stopped, the first note starts the clip at the bar the playhead is in and the rest follow at the clock's tempo. Controllers and each note's own expression (MPE) come along. The clip goes on a lane of its own where it would cover another. One undo step. Error 1004 when nothing was played.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Keep the note just played): {\"track\":\"bells\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track to capture on. Left out: every track that heard something."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_join",
    "method": "clips.join",
    "description": "Join clips on a track into one.\n\nMakes one clip from the first start to the last end that sounds like the clips did. MIDI clips merge their notes and controllers as heard (windows, loops and cut notes applied). Audio clips are rendered, with their gain, envelopes and fades, to a new file; gaps become silence and overlaps mix. The clips must be of one type; muted takes are refused. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Join two MIDI clips with a gap between them): {\"track\":\"bells\",\"clips\":[\"c1\",\"c2\"]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clips": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A clip's id, unique within the project."
          },
          "minItems": 2,
          "maxItems": 4096,
          "description": "The clips to join, at least two."
        }
      },
      "required": [
        "track",
        "clips"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_duplicate",
    "method": "clips.duplicate",
    "description": "Copy a clip to another place on its track.\n\nUndoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Copy a clip to quarter 8): {\"track\":\"bells\",\"clip\":\"c1\",\"start\":8}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "start": {
          "type": "number",
          "minimum": 0,
          "description": "Where the copy starts, in quarters on the track's clock."
        }
      },
      "required": [
        "track",
        "clip",
        "start"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_repeat",
    "method": "clips.repeat",
    "description": "Repeat a clip: copies one after another from its end, a number of them or up to a time.\n\nPuts copies of the clip on its track, the first starting where the clip ends and each next one where the last ends, like Duplicate after done several times. With `times`, that many copies; a clip already there is pushed along, as with any clip put on top of another. With `until` or `toEnd`, as many copies as it takes to reach that time (256 at most), the last one cut short to end there; the next clip on the clip's lane is a wall, and the copies stop at it. Give at most one of `times`, `until` and `toEnd`. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Three more of a one-bar clip): {\"track\":\"drums\",\"clip\":\"c1\",\"times\":3}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "times": {
          "type": "integer",
          "minimum": 1,
          "maximum": 64,
          "description": "How many copies. 1 when `until` and `toEnd` are left out too."
        },
        "until": {
          "type": "number",
          "minimum": 0,
          "description": "Fill up to this time, in seconds from the timeline start."
        },
        "toEnd": {
          "type": "boolean",
          "description": "Fill up to where the last clip of the project ends."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_setLoop",
    "method": "clips.setLoop",
    "description": "Loop the start of a clip's content.\n\nContent [0, loop) repeats for as long as the clip lasts. MIDI clips and audio clips that follow the tempo. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Loop the first bar): {\"track\":\"bells\",\"clip\":\"c1\",\"loop\":1}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "loop": {
          "type": "number",
          "minimum": 0,
          "description": "Loop length in quarters; 0 turns looping off."
        }
      },
      "required": [
        "track",
        "clip",
        "loop"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_setPattern",
    "method": "clips.setPattern",
    "description": "Write a MIDI clip as a text pattern.\n\nTurns a line of mini-notation, as live coders write it, into the clip's notes: `bd*2 [~ sn] hh*4`, `c4 e4 <g4 b4>`, `[c4,e4,g4] ~ c4'min7`, `bd(3,8) hh?`, `{bd sn hh}%4`. The text describes one cycle and its steps share the cycle equally. Words are drum names (bd, sn, hh, oh, cp, rim, lt, mt, ht, cr, rd, cb), note names (c4 is note 60; no octave means 4) note numbers, or steps of the clock's key (`s1 s3 s5`; `s1'` is the key's own chord on that step, `s5'7` its seventh; C major with no key). Patterns in steps are read again when the key changes. `~` is a rest, `[a b]` fits several steps into one, `a,b` plays together, `<a b>` takes turns each cycle, `a|b` takes one of them each cycle by chance (fixed when the text is read; eight cycles are written), `a*2` plays twice as fast, `a/2` half as fast, `a(3,8)` spreads 3 hits over 8 steps, `a?` plays half the time, `a^` is an accent and `a^0.4` a velocity, `a@3` lasts three steps, `a!3` repeats, `_` holds the step before. The clip's notes are replaced and it loops over as many cycles as the pattern needs to come round (at most 64). The clip keeps the text until its notes are edited another way. An empty pattern turns it back into an ordinary clip and keeps the notes. Runs when called, as an edit: nothing is evaluated while audio plays. Undoable. A pattern that cannot be read is error 1004 with `data.at`, the character it went wrong at.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Kick and snare, turn about, over four quarters): {\"track\":\"bells\",\"clip\":\"c1\",\"pattern\":\"bd sn bd sn\",\"cycle\":4}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "pattern": {
          "type": "string",
          "maxLength": 2000,
          "description": "The pattern text; empty to make the clip an ordinary one again."
        },
        "cycle": {
          "type": "number",
          "exclusiveMinimum": 0,
          "maximum": 1024,
          "description": "Quarters one cycle lasts. Left out: what the clip had before, or one bar of the track's clock."
        }
      },
      "required": [
        "track",
        "clip",
        "pattern"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_setFades",
    "method": "clips.setFades",
    "description": "Set an audio clip's fade-in and fade-out.\n\nEqual-power fades, in seconds. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Fade a sample in and out): {\"track\":\"bells\",\"clip\":\"c1\",\"fadeIn\":0.01,\"fadeOut\":0.5}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "fadeIn": {
          "type": "number",
          "minimum": 0,
          "default": 0,
          "description": "Fade-in in seconds."
        },
        "fadeOut": {
          "type": "number",
          "minimum": 0,
          "default": 0,
          "description": "Fade-out in seconds."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_crossfade",
    "method": "clips.crossfade",
    "description": "Crossfade an audio clip into the clip that follows it.\n\nFor an audio clip that plays at its own speed, with another audio clip starting exactly where it ends on the same lane (the two halves of a split, for example). The clip plays `seconds` more of its source past its end while it fades out, and the next clip fades in over the same time, both equal power, so the level holds across the join. The length is shortened to the source left after the clip's end and to the next clip's length. 0 removes the crossfade. It goes away by itself when an edit parts the two clips. Clips that follow the tempo are refused for now. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Smooth a cut): {\"track\":\"bells\",\"clip\":\"c1\",\"seconds\":0.05}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The earlier clip's id."
        },
        "seconds": {
          "type": "number",
          "minimum": 0,
          "maximum": 60,
          "default": 0.02,
          "description": "Crossfade length in seconds. 0 removes it."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_setWarp",
    "method": "clips.setWarp",
    "description": "Set an audio clip's warp markers.\n\nReplaces all of the clip's warp markers; an empty list removes them. Each marker pins a moment of the audio file to a content quarter, and the audio between two markers is stretched evenly, so a late hit can be pulled onto the beat without cutting the clip. Before the first marker and after the last the clip runs at its source tempo. A clip playing at its own speed starts following the tempo (sounding the same at today's tempo). Refused when two markers cross, lie outside the file, or stretch the audio by more than 8 times. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Play the first half second over a whole quarter): {\"track\":\"bells\",\"clip\":\"c1\",\"markers\":[{\"quarter\":0,\"time\":0},{\"quarter\":1,\"time\":0.25}]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "markers": {
          "type": "array",
          "items": {
            "type": "object",
            "required": [
              "quarter",
              "time"
            ],
            "additionalProperties": false,
            "properties": {
              "quarter": {
                "type": "number",
                "description": "Content quarter the moment plays at (quarter 0 of the content is the clip's start when its offset is 0)."
              },
              "time": {
                "type": "number",
                "minimum": 0,
                "description": "The moment, in seconds into the audio file."
              }
            },
            "description": "A warp marker: pins a moment of an audio file to a content quarter of a tempo-following clip."
          },
          "maxItems": 4096,
          "description": "The markers, in any order."
        }
      },
      "required": [
        "track",
        "clip",
        "markers"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_warpToGrid",
    "method": "clips.warpToGrid",
    "description": "Quantize audio: pull the hits of an audio clip onto the grid.\n\nFinds where sounds start in the clip (as clips.transients does), puts a warp marker on each, and moves each toward the nearest grid line of the timeline. The clip's ends stay where they are. Replaces the clip's warp markers; a clip at its own speed starts following the tempo. Hits that would need an extreme stretch are left alone. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "grid": {
          "type": "number",
          "exclusiveMinimum": 0,
          "maximum": 64,
          "default": 0.25,
          "description": "Quarters between grid lines (0.25 = sixteenths)."
        },
        "strength": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "default": 1,
          "description": "How far each hit moves toward its line, 0 to 1."
        },
        "sensitivity": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "default": 0.5,
          "description": "0 finds only strong hits, 1 soft attacks too."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_setGain",
    "method": "clips.setGain",
    "description": "Set a clip's gain.\n\nAudio clips. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Halve a sample's level): {\"track\":\"bells\",\"clip\":\"c1\",\"gain\":0.5}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "gain": {
          "type": "number",
          "minimum": 0,
          "maximum": 8,
          "description": "Linear gain, 0 to 8 (1 leaves the sound as it is)."
        }
      },
      "required": [
        "track",
        "clip",
        "gain"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_setFollowTempo",
    "method": "clips.setFollowTempo",
    "description": "Make an audio clip follow the track's tempo, or play at its own speed.\n\nFollowing the tempo time-stretches the sound (pitch stays). The clip then has a length, offset and loop in quarters like a MIDI clip. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A sample recorded at 100 bpm): {\"track\":\"bells\",\"clip\":\"c1\",\"on\":true,\"bpm\":100}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "on": {
          "type": "boolean",
          "description": "true to follow the tempo, false for the source's own speed."
        },
        "bpm": {
          "type": "number",
          "exclusiveMinimum": 0,
          "description": "The tempo the source was played at. Left out: the tempo at the clip now, so nothing changes until the tempo does."
        }
      },
      "required": [
        "track",
        "clip",
        "on"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_rename",
    "method": "clips.rename",
    "description": "Rename a clip.\n\nUndoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Name a clip): {\"track\":\"bells\",\"clip\":\"c1\",\"name\":\"Verse\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "name": {
          "type": "string",
          "maxLength": 200,
          "description": "The new name."
        }
      },
      "required": [
        "track",
        "clip",
        "name"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_setMuted",
    "method": "clips.setMuted",
    "description": "Mute or unmute a clip.\n\nA muted clip stays where it is but isn't heard, like an unused take. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Mute a clip): {\"track\":\"bells\",\"clip\":\"c1\",\"muted\":true}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "muted": {
          "type": "boolean",
          "description": "True to silence the clip."
        }
      },
      "required": [
        "track",
        "clip",
        "muted"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_setColour",
    "method": "clips.setColour",
    "description": "Give a clip a colour of its own.\n\nA clip is drawn in its track's colour until it has one of its own: one of the theme's six, 0 to 5, the ones clocks, groups and markers use. -1 takes it away. Handy for marking sections or takes. Copies and pieces split from the clip keep it. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Colour a clip): {\"track\":\"bells\",\"clip\":\"c1\",\"colour\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "colour": {
          "type": "integer",
          "minimum": -1,
          "maximum": 5,
          "description": "0 to 5 for one of the theme's six colours, -1 for the track's colour again."
        }
      },
      "required": [
        "track",
        "clip",
        "colour"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_setLane",
    "method": "clips.setLane",
    "description": "Move a clip to another lane.\n\nLanes are rows within one track, so takes can sit above each other. Muting decides what is heard. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Put a clip on the second lane): {\"track\":\"bells\",\"clip\":\"c1\",\"lane\":1}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "lane": {
          "type": "integer",
          "minimum": 0,
          "maximum": 63,
          "description": "0 for the first lane."
        }
      },
      "required": [
        "track",
        "clip",
        "lane"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_comp",
    "method": "clips.comp",
    "description": "Choose which take is heard over a range (comping).\n\nMakes the clip the one heard from start to end. Other clips of the same type (audio or MIDI) that overlap the range are split at its edges and their pieces inside are muted; the chosen clip is split the same way and its piece inside is unmuted. Leave out start and end for the whole clip. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Use the second take for quarters 1 to 3): {\"track\":\"bells\",\"clip\":\"c2\",\"start\":1,\"end\":3}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "start": {
          "type": "number",
          "minimum": 0,
          "description": "Quarters on the track's clock. Left out: the clip's start."
        },
        "end": {
          "type": "number",
          "minimum": 0,
          "description": "Quarters on the track's clock. Left out: the clip's end."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_setEnvelope",
    "method": "clips.setEnvelope",
    "description": "Replace an audio clip's gain envelope.\n\nPoints are placed by source time, so the shape stays on the sound when the clip is trimmed, split or stretched. An empty list makes the clip flat again. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Duck the tail of a sample): {\"track\":\"bells\",\"clip\":\"c1\",\"envelope\":[{\"at\":0.5,\"gain\":1},{\"at\":0,\"gain\":1},{\"at\":1,\"gain\":0.25}]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "envelope": {
          "type": "array",
          "items": {
            "type": "object",
            "required": [
              "at",
              "gain"
            ],
            "additionalProperties": false,
            "description": "A point of an audio clip's gain envelope. The gain moves in a straight line between points; before the first and after the last point the nearest one holds.",
            "properties": {
              "at": {
                "type": "number",
                "minimum": 0,
                "description": "Seconds into the source audio (not the clip), so the envelope stays with the sound when the clip is trimmed, split or stretched."
              },
              "gain": {
                "type": "number",
                "minimum": 0,
                "maximum": 8,
                "description": "Linear gain: 1 leaves the sound as it is, 0.5 is about -6 dB, 0 is silent."
              }
            }
          },
          "maxItems": 100000,
          "description": "The new points, in any order."
        }
      },
      "required": [
        "track",
        "clip",
        "envelope"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_reverse",
    "method": "clips.reverse",
    "description": "Play an audio clip backwards.\n\nWrites a reversed copy of the source next to the project's audio and points the clip at it; the same stretch of sound plays in the same place, back to front. The envelope is mirrored with it. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Reverse a sample): {\"track\":\"bells\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_normalize",
    "method": "clips.normalize",
    "description": "Set an audio clip's gain so its loudest moment reaches a level.\n\nMeasures the loudest sample the clip plays (after its envelope) and sets the clip gain. The audio file is not changed. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Normalize to -1 dBFS): {\"track\":\"bells\",\"clip\":\"c1\",\"peak\":-1}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "peak": {
          "type": "number",
          "minimum": -60,
          "maximum": 6,
          "default": 0,
          "description": "The level to reach, in dBFS."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_transients",
    "method": "clips.transients",
    "description": "Find where sounds start inside an audio clip.\n\nDrum hits, plucks and note attacks, as quarters on the track's clock, at least 50 ms apart. Nothing within 10 ms of the clip start is listed. Nothing changes; use clips.slice to cut there.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (A single bell has no cut points after its start): {\"track\":\"bells\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "sensitivity": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "default": 0.5,
          "description": "0 finds only strong hits, 1 soft attacks too."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_toMidi",
    "method": "clips.toMidi",
    "description": "Write the notes heard in an audio clip as a MIDI clip.\n\nListens to an audio clip and adds a MIDI clip with what it hears, at the same place and of the same length. Mode melody follows one note at a time (a voice, a bass, a lead; about 40 Hz to 1500 Hz; chords are not understood). Mode expressive is melody that also gives each note the pitch movement heard inside it (vibrato, a scoop, drift) as the note's own bend, as an MPE controller would have played it, and joins two notes connected by a slide into one bent note. Mode drums turns each hit into a kick (note 36), snare (38) or closed hi-hat (42) by where its energy sits, an open hi-hat (46) or crash cymbal (49) when a bright hit rings on, or a low, mid or high tom (45, 47, 50) when it rings at a clear pitch. The notes go on toTrack, or on a new track when it is left out: a MIDI track for a melody (expressive too), a trigger track with the Drum Machine for drums. The audio clip stays as it is. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Turn a bell sample into its note on a new track): {\"track\":\"bells\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "mode": {
          "type": "string",
          "enum": [
            "melody",
            "expressive",
            "drums"
          ],
          "default": "melody",
          "description": "melody (one note at a time), expressive (melody with each note's pitch movement as its own bend) or drums."
        },
        "toTrack": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track that holds notes, to put the clip on. Left out: a new track."
        },
        "sensitivity": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "default": 0.5,
          "description": "0 keeps only clear, loud notes and strong hits; 1 takes quiet ones too."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_toTracksByPitch",
    "method": "clips.toTracksByPitch",
    "description": "Put each pitch of a MIDI clip on a track of its own.\n\nFor every pitch in the clip a copy of the clip's track is made right below it, with its sounds, settings and mix strip and without its clips, named after the track and the note (`Drums C1`), the highest pitch on top. Each gets a clip in the same place holding that pitch's notes as they are heard (loops unrolled). The clip itself stays where it is, so mute or remove it once the new tracks play. Use it to give the kick, the snare and the hats of one drum clip their own tracks and strips. Refused when the clip's notes are all of one pitch or of more than 16. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A kick and a snare each get a track): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_callAndAnswer",
    "method": "clips.callAndAnswer",
    "description": "Split a part into a call and an answer on two tracks.\n\nA copy of the clip's track is made right below it, with its sounds, settings and mix strip and without its clips, named after the track (`Lead answer`). The two then trade phrases of `bars` bars, counted from the clip's start: the clip keeps what it plays in the first, third and fifth phrase, and the new track gets a clip in the same place with the phrases between. Both hold the notes as they were heard (loops unrolled; a linked clip is unlinked and a clip written as a pattern becomes plain notes). Give the new track another instrument, an octave (`tracks.transpose`) or a place in the stereo field and one line becomes a conversation. Refused when `bars` is not 1, 2 or 4 or when one side would be left with no notes. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Two bars become a bar each): {\"track\":\"drums\",\"clip\":\"c1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "bars": {
          "type": "integer",
          "enum": [
            1,
            2,
            4
          ],
          "default": 1,
          "description": "How long each phrase is: 1 (the default), 2 or 4 bars."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_fromLooper",
    "method": "clips.fromLooper",
    "description": "Keep a Looper's loop as an audio clip.\n\nWrites what the built-in Looper in a track's slot holds to a WAV file in the project's audio folder and adds it as an audio clip: on toTrack, or on the looper's own track when that is an audio track, or else on a new audio track beside it. The clip starts at start, or at the bar line at or before the playhead, is as long as the loop and follows the tempo from the tempo it was looped at. The looper keeps its loop and goes on playing; stop or clear it yourself (its mode and clear parameters). Refused while the loop's first pass is still being recorded. One undo step. See docs/LOOPER.md.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot the Looper is in (1 and up)."
        },
        "toTrack": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "An audio track to put the clip on. Left out: the looper's track if it is an audio track, else a new audio track."
        },
        "start": {
          "type": "number",
          "minimum": 0,
          "description": "Where the clip starts, in quarters on the track's clock. Left out: the bar line at or before the playhead."
        }
      },
      "required": [
        "track",
        "slot"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_slice",
    "method": "clips.slice",
    "description": "Cut a clip into pieces.\n\nSplits at each position in `at` that is inside the clip. With `bars`, at each bar line inside it, following meter changes. With `every`, every so many quarters, counted from the bar line before the clip so the cuts sit on the grid (`1` is quarter notes, `0.5` eighths). With none of them, at the transients clips.transients finds. Give at most one of `at`, `bars` and `every`. The pieces come back left to right and the first keeps the clip's id. One undo step for the whole slice. Use the grid to rearrange a part bar by bar or to chop a loop into steps.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Cut a clip into quarters): {\"track\":\"bells\",\"clip\":\"c1\",\"at\":[3,1,2,7]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "at": {
          "type": "array",
          "items": {
            "type": "number"
          },
          "maxItems": 4096,
          "description": "Where to cut, in quarters on the track's clock. Positions outside the clip are skipped."
        },
        "bars": {
          "type": "boolean",
          "description": "True to cut at every bar line inside the clip."
        },
        "every": {
          "type": "number",
          "exclusiveMinimum": 0,
          "description": "Cut every so many quarters, on the grid."
        },
        "sensitivity": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "default": 0.5,
          "description": "Without `at`: how readily transients are found, 0 to 1."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_peaks",
    "method": "clips.peaks",
    "description": "Read an audio clip's waveform for drawing.\n\nThe lowest and highest sample of each of `points` equal pieces of the source (all channels together). Nothing changes.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Four points of a bell): {\"track\":\"bells\",\"clip\":\"c1\",\"points\":4}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "points": {
          "type": "integer",
          "minimum": 1,
          "maximum": 8192,
          "default": 512,
          "description": "How many pieces."
        },
        "from": {
          "type": "integer",
          "minimum": 0,
          "description": "First source frame. Default: the start of the source."
        },
        "to": {
          "type": "integer",
          "minimum": 0,
          "description": "Source frame to stop before. Default: the end of the source."
        }
      },
      "required": [
        "track",
        "clip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "ports_register",
    "method": "ports.register",
    "description": "Register an output port: this connection then receives a ports.frame event for it about rateHz times a second, ahead of time.\n\nFor drivers such as DMX lighting. The port goes away when this connection closes. Registering an id again from the same connection updates it.\n\nCan fail with: 1004 Invalid value.\n\nExample (Register a DMX port): {\"id\":\"dmx\",\"name\":\"DMX\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 100,
          "description": "The port's id, unique in this session."
        },
        "name": {
          "type": "string",
          "maxLength": 200,
          "description": "A display name. Default: the id."
        },
        "rateHz": {
          "type": "number",
          "minimum": 1,
          "maximum": 1000,
          "description": "Default 40."
        },
        "latencyMs": {
          "type": "number",
          "minimum": 0,
          "maximum": 2000,
          "description": "Default 0."
        },
        "leadMs": {
          "type": "number",
          "minimum": 10,
          "maximum": 2000,
          "description": "Default 120."
        },
        "mirror": {
          "type": "string",
          "description": "Receive the frames of the tracks routed to this other port as well, e.g. a visualizer next to a driver."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "ports_unregister",
    "method": "ports.unregister",
    "description": "Remove an output port this connection registered.\n\nCan fail with: 1001 Not found.\n\nExample (Remove the DMX port): {\"id\":\"dmx\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "description": "The port's id."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "ports_list",
    "method": "ports.list",
    "description": "List the output ports registered now.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "signals_registerType",
    "method": "signals.registerType",
    "description": "Offer a kind of signal track (its lanes, port and mixer controls) that people can add from the app or tracks.add.\n\nGoes away when this connection closes; tracks already made from it stay.\n\nCan fail with: 1004 Invalid value.\n\nExample (Offer a one-channel light): {\"id\":\"org.example/light\",\"name\":\"Light\",\"port\":\"dmx\",\"lanes\":[{\"id\":\"dim\",\"name\":\"Dimmer\",\"min\":0,\"max\":255,\"address\":\"1/1\"}]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The type's id; use your extension id as a prefix, e.g. org.example.dmx/light."
        },
        "name": {
          "type": "string",
          "maxLength": 200,
          "description": "A display name, also the base of new tracks' names."
        },
        "port": {
          "type": "string",
          "description": "Port for new tracks."
        },
        "loop": {
          "type": "number",
          "minimum": 0,
          "description": "Loop length for new tracks in quarters; 0 for none."
        },
        "lanes": {
          "type": "array",
          "items": {
            "type": "object",
            "additionalProperties": false,
            "required": [
              "id"
            ],
            "description": "One lane of a signal track: a curve (a value over time) or cues (moments). The core does not interpret address; the port does.",
            "properties": {
              "id": {
                "type": "string",
                "minLength": 1,
                "maxLength": 100
              },
              "name": {
                "type": "string",
                "maxLength": 200
              },
              "kind": {
                "type": "string",
                "enum": [
                  "curve",
                  "cues"
                ]
              },
              "min": {
                "type": "number"
              },
              "max": {
                "type": "number"
              },
              "default": {
                "type": "number"
              },
              "address": {
                "type": "string",
                "maxLength": 200,
                "description": "Where the port sends this lane, e.g. \"1/12\" for DMX universe 1, channel 12."
              },
              "points": {
                "type": "array",
                "items": {
                  "type": "object",
                  "additionalProperties": false,
                  "required": [
                    "quarter",
                    "value"
                  ],
                  "properties": {
                    "quarter": {
                      "type": "number",
                      "minimum": 0,
                      "description": "Position in quarter notes on the track's clock (within the loop, if the track loops)."
                    },
                    "value": {
                      "type": "number"
                    },
                    "step": {
                      "type": "boolean",
                      "description": "Hold this value until the next point instead of ramping to it."
                    }
                  }
                }
              },
              "cues": {
                "type": "array",
                "items": {
                  "type": "object",
                  "additionalProperties": false,
                  "required": [
                    "quarter",
                    "name"
                  ],
                  "properties": {
                    "quarter": {
                      "type": "number",
                      "minimum": 0
                    },
                    "name": {
                      "type": "string",
                      "maxLength": 200
                    },
                    "data": {
                      "description": "Anything; passed to the port with the cue."
                    }
                  }
                }
              },
              "level": {
                "type": "boolean",
                "description": "A level, such as a dimmer: the intensity of the groups the track sits in scales it toward min. Default false."
              }
            }
          },
          "description": "Template lanes for new tracks."
        },
        "controls": {
          "type": "array",
          "description": "Mixer controls for tracks of this type, kept as declared."
        }
      },
      "required": [
        "id",
        "name",
        "lanes"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "signals_listTypes",
    "method": "signals.listTypes",
    "description": "List the signal track types offered now.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "signals_get",
    "method": "signals.get",
    "description": "A signal track's lanes, loop and port.\n\nCan fail with: 1001 Not found.\n\nExample (Read a new signal track): {\"track\":\"t3\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A signal track's id."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "signals_set",
    "method": "signals.set",
    "description": "Change a signal track's port, loop or lanes (all lanes at once). Leave a field out to keep it. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Loop a 7/8 bar on the DMX port): {\"track\":\"t3\",\"port\":\"dmx\",\"loop\":3.5}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A signal track's id."
        },
        "port": {
          "type": "string",
          "description": "Output port id; \"\" for none."
        },
        "loop": {
          "type": "number",
          "minimum": 0,
          "description": "Repeat every this many quarters; 0 plays once."
        },
        "lanes": {
          "type": "array",
          "items": {
            "type": "object",
            "additionalProperties": false,
            "required": [
              "id"
            ],
            "description": "One lane of a signal track: a curve (a value over time) or cues (moments). The core does not interpret address; the port does.",
            "properties": {
              "id": {
                "type": "string",
                "minLength": 1,
                "maxLength": 100
              },
              "name": {
                "type": "string",
                "maxLength": 200
              },
              "kind": {
                "type": "string",
                "enum": [
                  "curve",
                  "cues"
                ]
              },
              "min": {
                "type": "number"
              },
              "max": {
                "type": "number"
              },
              "default": {
                "type": "number"
              },
              "address": {
                "type": "string",
                "maxLength": 200,
                "description": "Where the port sends this lane, e.g. \"1/12\" for DMX universe 1, channel 12."
              },
              "points": {
                "type": "array",
                "items": {
                  "type": "object",
                  "additionalProperties": false,
                  "required": [
                    "quarter",
                    "value"
                  ],
                  "properties": {
                    "quarter": {
                      "type": "number",
                      "minimum": 0,
                      "description": "Position in quarter notes on the track's clock (within the loop, if the track loops)."
                    },
                    "value": {
                      "type": "number"
                    },
                    "step": {
                      "type": "boolean",
                      "description": "Hold this value until the next point instead of ramping to it."
                    }
                  }
                }
              },
              "cues": {
                "type": "array",
                "items": {
                  "type": "object",
                  "additionalProperties": false,
                  "required": [
                    "quarter",
                    "name"
                  ],
                  "properties": {
                    "quarter": {
                      "type": "number",
                      "minimum": 0
                    },
                    "name": {
                      "type": "string",
                      "maxLength": 200
                    },
                    "data": {
                      "description": "Anything; passed to the port with the cue."
                    }
                  }
                }
              },
              "level": {
                "type": "boolean",
                "description": "A level, such as a dimmer: the intensity of the groups the track sits in scales it toward min. Default false."
              }
            }
          },
          "description": "Every lane, replacing the current ones."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "signals_setLane",
    "method": "signals.setLane",
    "description": "Add or replace one lane of a signal track (matched by id). One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Fade up over a bar): {\"track\":\"t3\",\"lane\":{\"id\":\"value\",\"points\":[{\"quarter\":0,\"value\":0},{\"quarter\":4,\"value\":1}]}}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A signal track's id."
        },
        "lane": {
          "type": "object",
          "additionalProperties": false,
          "required": [
            "id"
          ],
          "description": "The lane; an existing lane with the same id is replaced.",
          "properties": {
            "id": {
              "type": "string",
              "minLength": 1,
              "maxLength": 100
            },
            "name": {
              "type": "string",
              "maxLength": 200
            },
            "kind": {
              "type": "string",
              "enum": [
                "curve",
                "cues"
              ]
            },
            "min": {
              "type": "number"
            },
            "max": {
              "type": "number"
            },
            "default": {
              "type": "number"
            },
            "address": {
              "type": "string",
              "maxLength": 200,
              "description": "Where the port sends this lane, e.g. \"1/12\" for DMX universe 1, channel 12."
            },
            "points": {
              "type": "array",
              "items": {
                "type": "object",
                "additionalProperties": false,
                "required": [
                  "quarter",
                  "value"
                ],
                "properties": {
                  "quarter": {
                    "type": "number",
                    "minimum": 0,
                    "description": "Position in quarter notes on the track's clock (within the loop, if the track loops)."
                  },
                  "value": {
                    "type": "number"
                  },
                  "step": {
                    "type": "boolean",
                    "description": "Hold this value until the next point instead of ramping to it."
                  }
                }
              }
            },
            "cues": {
              "type": "array",
              "items": {
                "type": "object",
                "additionalProperties": false,
                "required": [
                  "quarter",
                  "name"
                ],
                "properties": {
                  "quarter": {
                    "type": "number",
                    "minimum": 0
                  },
                  "name": {
                    "type": "string",
                    "maxLength": 200
                  },
                  "data": {
                    "description": "Anything; passed to the port with the cue."
                  }
                }
              }
            },
            "level": {
              "type": "boolean",
              "description": "A level, such as a dimmer: the intensity of the groups the track sits in scales it toward min. Default false."
            }
          }
        }
      },
      "required": [
        "track",
        "lane"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "project_preload",
    "method": "project.preload",
    "description": "Read the next project ahead of time, while this one keeps playing, so project.open of the same path starts at once.\n\nReads the project file, its audio clips and its Faust modules and plugins (in the background; show.get says when they are ready). Only one project is preloaded at a time: preloading another replaces it, and opening a different project drops it. If the file changes before it opens, it is read again. Only from programs on this computer.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\n\nCan fail with: 1006 Failed; 1007 Only from this computer.\n\nExample (Preload the next song): {\"path\":\"{tmp}/next-song\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "path": {
          "type": "string",
          "minLength": 1,
          "maxLength": 4096,
          "description": "The folder or file, as for project.open."
        }
      },
      "required": [
        "path"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "show_get",
    "method": "show.get",
    "description": "Performance mode: whether show-safe is on, and the preloaded next project.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "show_set",
    "method": "show.set",
    "description": "Turn show-safe mode on or off.\n\nWhile it is on, methods that change the project's structure (adding or removing tracks, clips, buses and slots, changing meters and links, installing extensions, starting an export) are refused with error 1010, from the API and in the app. Playing, stopping, tempo, mixing, muting and opening projects still work. It is not saved in the project.\n\nExample (Lock the show): {\"safe\":true}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "safe": {
          "type": "boolean",
          "description": "True to lock structural edits."
        }
      },
      "required": [
        "safe"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "bus_post",
    "method": "bus.post",
    "description": "Send a message to every client listening for bus.message: a way for an extension's panel and its process (or two extensions) to talk.\n\nMessages are not stored: only connections subscribed at the time get them, the sender included. Keep them small (64 KB at most).\n\nExample (Ask a setlist for its state): {\"topic\":\"org.example.demo\",\"data\":{\"want\":\"state\"}}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "topic": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "What the message is about; use your extension id, or id/something."
        },
        "data": {
          "description": "Anything JSON."
        }
      },
      "required": [
        "topic"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "clips_setControls",
    "method": "clips.setControls",
    "description": "Replace a MIDI clip's controller points: CCs, pitch bend and pressure.\n\nEach point sends one MIDI message when the clip plays it (at the same moment, before any note that starts there). Loops and offsets apply as for notes. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A mod wheel swell): {\"track\":\"bells\",\"clip\":\"c1\",\"controls\":[{\"start\":0,\"cc\":1,\"value\":0},{\"start\":2,\"cc\":1,\"value\":1},{\"start\":1,\"cc\":128,\"value\":0.5}]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "clip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clip's id."
        },
        "controls": {
          "type": "array",
          "items": {
            "type": "object",
            "required": [
              "start",
              "cc",
              "value"
            ],
            "additionalProperties": false,
            "description": "One controller message in a MIDI clip. The value holds until the next point for the same controller.",
            "properties": {
              "start": {
                "type": "number",
                "minimum": 0,
                "description": "Quarters from the clip start."
              },
              "cc": {
                "type": "integer",
                "minimum": 0,
                "maximum": 129,
                "description": "0 to 127: a MIDI control change (1 is the mod wheel, 64 sustain, 74 brightness). 128: pitch bend. 129: channel pressure."
              },
              "value": {
                "type": "number",
                "minimum": 0,
                "maximum": 1,
                "description": "0 to 1. For pitch bend 0.5 is the middle (no bend)."
              }
            }
          },
          "maxItems": 100000,
          "description": "The new points, in any order."
        }
      },
      "required": [
        "track",
        "clip",
        "controls"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_list",
    "method": "markers.list",
    "description": "List the markers, in time order.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_add",
    "method": "markers.add",
    "description": "Add a marker at a time on the timeline.\n\nUndoable. Without a name it gets the next free letter (A, B, ...). A marker is also a cue: it joins the cue list, after the cue of the marker before it in time.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1010 Show-safe mode is on.\n\nExample (Mark the chorus): {\"seconds\":32,\"name\":\"Chorus\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "seconds": {
          "type": "number",
          "minimum": 0,
          "description": "Seconds from the start."
        },
        "name": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "Shown in the markers lane."
        },
        "colour": {
          "type": [
            "integer",
            "null"
          ],
          "minimum": 0,
          "maximum": 63,
          "description": "Index into the theme's clock colours; null or left out for the default."
        },
        "end": {
          "type": [
            "number",
            "null"
          ],
          "minimum": 0,
          "description": "Its end marker, in seconds, after the marker (its section and cue end there); left out for none."
        }
      },
      "required": [
        "seconds"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_writeForm",
    "method": "markers.writeForm",
    "description": "Lay a song's form out as markers, written as text.\n\nTakes the sections of a song with their lengths in bars, such as `Intro 4 | Verse 8 | Chorus 8 | Verse 8 | Chorus 8 | Outro 4`, and puts a marker at the start of each, counted in bars of the clock from the bar line at or after `at`, plus one named End where the last section ends. Sections are separated by `|`, commas or line breaks; a section with no number gets eight bars; `Verse x8` and `Verse: 8 bars` read the same as `Verse 8`. Sections of the same name share a colour. Markers that were inside the stretch go. The sections can then be selected, duplicated, moved and deleted by their markers (`markers.duplicateSection` and the others). One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A short song at 120 BPM in 4/4): {\"text\":\"Intro 2 | Verse 4 | Chorus 4 | Verse 4\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "text": {
          "type": "string",
          "minLength": 1,
          "maxLength": 4000,
          "description": "The sections, for example `Intro 4 | Verse 8 | Chorus 8`."
        },
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock whose bars are counted. The first clock when left out."
        },
        "at": {
          "type": "number",
          "minimum": 0,
          "description": "Seconds from the start where the form begins; it starts on the bar line at or after this. Default 0."
        },
        "replace": {
          "type": "boolean",
          "description": "`true` also removes the markers after the end of the form, so a changed form replaces the old one whole. Default `false`: only markers inside the stretch the form covers go."
        }
      },
      "required": [
        "text"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_fromClips",
    "method": "markers.fromClips",
    "description": "Mark the sections of a song arranged without markers, from where the playing tracks change.\n\nFor a song that was built by arranging clips and never given markers. Bar by bar of the clock, the tracks with a clip that is not muted are taken, and a marker goes on each bar line where that set of tracks differs from the bar before: where the drums come in, where the lead drops out. Stretches with the same tracks playing get the same letter and colour (A, B, A, C), so a returning verse shows as one; a stretch where nothing plays gets no marker. The letters are names to replace (`markers.update`, or `markers.writeForm` with `replace`), and from there every section tool works. One undo step. Refused when the song already has markers, when it holds no clips, or when the same tracks play from start to end.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock whose bars are counted. The first clock when left out."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_nameByParts",
    "method": "markers.nameByParts",
    "description": "Name sections that only have letters, from how many tracks play in each.\n\nThe step after `markers.fromClips`, or for markers dropped in without names: a section whose name is a single letter, `Section 3` or `Marker 2` gets a name from how full it is on the clock. The sections with the most tracks playing become `Chorus`, thinner ones `Verse`, a thinner first section `Intro`, a thinner last one `Outro`, and a section in the middle with half the tracks or fewer, after a chorus, `Breakdown`. A marker with a name somebody chose keeps it, and markers of one name share a colour. It is a first guess to correct with `markers.update`; the names then steer `markers.arrangeByName`, `markers.fillSections` and the chord chart. One undo step. Refused when there are fewer than two sections, when every section already has a name, or when as many tracks play in every section.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock whose bars are counted. The first clock when left out."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_form",
    "method": "markers.form",
    "description": "Read the song's sections back as text.\n\nThe markers as a form, `Intro 4 | Verse 8 | Chorus 8`: each marker's name and how many bars of the clock lie between it and the next marker (to the nearest bar, one at least). A last marker named `End` closes the form and is not a section; without one, the last section runs to the end of the last clip, and has no number when nothing follows its marker. Change the text and hand it to `markers.writeForm` with `at` to lay the song out again. Changes nothing. `text` is empty when the project has no markers.\n\nCan fail with: 1001 Not found; 1004 Invalid value.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock whose bars are counted. The first clock when left out."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_outline",
    "method": "markers.outline",
    "description": "Read the song as sections: where each is, its chords and which tracks play in it.\n\nThe whole arrangement in one read, for an agent (or a script) to take in before changing anything. Each marker starts a section that runs to the next marker, to its own end marker, or to the end of the last clip; what lies before the first marker is a section without a marker, and a song without markers is one section. Every section has its place in seconds, its first bar (counted from 1) and its length in bars of the clock, the chords sounding in it written bar by bar (`Am F | C G`, at most 64 bars; a bar without a new chord repeats the one still sounding; empty without chords) and the ids of the tracks that sound in it: those with a clip there that is not muted. `text` says the same in one line a section. Changes nothing. `style` names the feel the song is played in when its drums play one of the styles' stock beats, so a part added later (`markers.addBridge`, `clips.partsFromChords` with the same `style`) can match.\n\nCan fail with: 1001 Not found; 1004 Invalid value.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "clock": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The clock whose bars and chords to read. Default: the first clock."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_update",
    "method": "markers.update",
    "description": "Rename, move or recolour a marker.\n\nUndoable. Only the fields given change. Moving a marker moves its end marker with it, unless end is given too.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Move a marker): {\"id\":\"m1\",\"seconds\":40}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker."
        },
        "name": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "New name."
        },
        "seconds": {
          "type": "number",
          "minimum": 0,
          "description": "New time, seconds from the start."
        },
        "colour": {
          "type": [
            "integer",
            "null"
          ],
          "minimum": 0,
          "maximum": 63,
          "description": "Index into the theme's clock colours; null for the default."
        },
        "end": {
          "type": [
            "number",
            "null"
          ],
          "minimum": 0,
          "description": "Its end marker, in seconds, after the marker; null removes it. Left out on update, the end moves with the marker."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_remove",
    "method": "markers.remove",
    "description": "Remove a marker.\n\nUndoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Remove a marker): {\"id\":\"m1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_duplicateSection",
    "method": "markers.duplicateSection",
    "description": "Play a section twice: the stretch from a marker to the next one.\n\nA section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The section is repeated right after itself on every track, as `project.duplicateTime` does over that stretch (see it for what moves), and the copy gets a marker of its own with the section's name and colour. One undo step. Refused when nothing comes after the marker.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The verse twice): {\"id\":\"m1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_fillSections",
    "method": "markers.fillSections",
    "description": "Copy a section's clips over every other section of the same name.\n\nA section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. Every other section whose marker has the same name is cleared and gets copies of this section's clips, each as far into its section as the original is into this one: write the verse once, then fill every Verse with it. A section shorter than this one gets as much as fits, the last clip cut at its end; a longer one is left empty after the copies. Clips that cross this section's edges are cut there first. Markers, chords, tempo and meter stay as they are, and automation is copied with the clips when automation follows clips. One undo step. Refused when the marker has no name or no other section carries it.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Every verse like the first): {\"id\":\"m1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_transposeSection",
    "method": "markers.transposeSection",
    "description": "Move one section up or down by semitones: its notes and its chords.\n\nA section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The notes of the MIDI clips in it move by `semitones` on every MIDI track without a drum machine, and so do the chords over it on every clock: the last chorus a tone higher in one call. Clips that cross the section's edges are cut there, a linked clip in the section becomes its own, and the chord lane gets a chord at each edge where one is needed so the chords outside read as before. Keys and key changes stay unless `key` is true; audio clips are not changed. One undo step. Refused when the marker starts no section. With `toEnd` the move does not stop at the section's end: every clip, chord and (with `key`) key change from the marker to the end of the song moves, and nothing is put back afterwards. That is the lift into a last chorus that stays up; in the app it is From here to the end on the same menu. With `tracks` only those tracks' notes move and the chords and keys stay where they are, whatever `key` says: one part an octave higher for the last chorus. A track with a drum machine is refused there.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The second half of a clip up a tone): {\"id\":\"m1\",\"semitones\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "semitones": {
          "type": "integer",
          "minimum": -24,
          "maximum": 24,
          "description": "How far to move, -24 to 24, not 0."
        },
        "key": {
          "type": "boolean",
          "default": false,
          "description": "Move the key too over the section, on every clock that has one: a key change at the section's start and one back at its end (the clock's own key when the section starts the song). The app's menu does. Default false."
        },
        "toEnd": {
          "type": "boolean",
          "default": false,
          "description": "Move everything from the marker to the end of the song, not only its section. Default false."
        },
        "tracks": {
          "type": "array",
          "minItems": 1,
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track's id, such as \"drums\"."
          },
          "description": "Move only these tracks' notes, and leave the chords and keys alone. Left out: every pitched MIDI track, and the chords."
        }
      },
      "required": [
        "id",
        "semitones"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_fadeSection",
    "method": "markers.fadeSection",
    "description": "Fade the song out, or in, over a section.\n\nA section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The fade is written as volume automation on everything that reaches the mix outputs directly: the groups sent there and any track sent straight there. `out` falls from the level at the section's start to silence at its end; `in` rises from silence to the level at its end. The ramp falls fast and eases, which sounds even. Volume automation outside the section reads as before, except that a fade out of the last section stays silent after it, so reverb tails do not come back. The points are ordinary automation: edit them in the lanes or with mixer.setAutomation. One undo step. Refused when the marker starts no section.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Fade out from the chorus to the end): {\"id\":\"m1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "direction": {
          "type": "string",
          "enum": [
            "out",
            "in"
          ],
          "default": "out",
          "description": "Default out."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_fadeOutEnding",
    "method": "markers.fadeOutEnding",
    "description": "End the song the way records do: the last section once more, fading out.\n\nFinds the last section that holds clips, plays it once more straight after itself (as `markers.duplicateSection` does, with a marker of the same name) and fades the repeat out on every strip that reaches the mix outputs (as `markers.fadeSection` does). One undo step. It returns the repeat's marker and how many strips got the fade. In the app it is End the song on a repeat that fades out on the timeline's menu. Refused when the song has no markers, when no section holds clips, or when nothing reaches the outputs.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_repeatLifted",
    "method": "markers.repeatLifted",
    "description": "Play the last chorus once more, a step higher.\n\nThe oldest trick for a last chorus: play it again and take the song up. The section at `id` (left out: the last section whose name starts with Chorus, Refrain or Hook and that holds clips) is played once more right after itself, as `markers.duplicateSection` does, and everything from the repeat to the end of the song moves up by `semitones`: the notes on every pitched track, the chords, and the key where a clock has one, as `markers.transposeSection` does with `key` and `toEnd`. What follows the chorus, an outro for instance, moves later and stays in the new key. Drum tracks and audio clips are repeated but not transposed. One undo step. The app has this on the timeline's menu as Repeat the last chorus. Refused when no section is named for a chorus and no `id` is given, when the marker starts no section, or when the section holds no clips.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker of the section to repeat. Left out: the last section named Chorus, Refrain or Hook."
        },
        "semitones": {
          "type": "integer",
          "minimum": 1,
          "maximum": 4,
          "default": 2,
          "description": "How far up the repeat and what follows go. Default 2, a whole tone."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_addIntro",
    "method": "markers.addIntro",
    "description": "Add an intro made of the song's opening bars.\n\nA song that starts at full strength gets a way in: its first `bars` (of the first clock) are played once more before it under a new marker named Intro, and in that copy the drum tracks and the lowest pitched part rest (their clips there are muted, as `markers.muteTrack` does), so the band comes in where the song used to start. Chords, key changes, automation and everything after move later with the song. The marker the song started with moves to where it now starts; a song without one gets a marker named Section there. Nothing is muted when that would leave the intro silent. One undo step. Refused when nothing plays in those bars or the song already starts with a section named Intro.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Two bars of intro without the drums): {\"bars\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "bars": {
          "type": "integer",
          "minimum": 1,
          "maximum": 16,
          "default": 4,
          "description": "How many bars the intro takes. Default 4."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_addBridge",
    "method": "markers.addBridge",
    "description": "Add a bridge before the last chorus: new bars, chords of the key and a part on every track.\n\nA song of verses and choruses wants to go somewhere else once before the end. This opens an empty section of `bars` bars named Bridge before the marker `before` (left out: the last marker whose name starts with Chorus, Refrain or Hook), as `markers.insertSection` does, so everything from there on moves later. It then writes four chords of the key over it on the first clock, each for a quarter of the bridge, that leave home and end on the chord that leads back: `vi | IV | ii | V` in a major key, `VI | VII | iv | V` in a minor one (`chords` returns them as written, to read or to change with `clocks.writeChords`). Last, every track gets a part from those chords, as `clips.partsFromChords` does, in the song's own style or the `style` asked for; `clips` lists them and is empty when no track could take one. One undo step. `markers.arrangeByName` afterwards lets the drums and the lead sit out of it, and `markers.dynamicsByName` brings it down. The app has this on the timeline's menu as Add a bridge before the last chorus. Refused when no section is named for a chorus and no `before` is given, when the first clock has no key at the marker, or when the key's scale has no such chords.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Four bars before the chorus): {\"bars\":4}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "before": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the bridge leads into. Left out: the last marker named Chorus, Refrain or Hook."
        },
        "bars": {
          "type": "integer",
          "enum": [
            4,
            8,
            16
          ],
          "default": 8,
          "description": "How long the bridge is. Default 8."
        },
        "style": {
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
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_addPreChorus",
    "method": "markers.addPreChorus",
    "description": "Add a pre-chorus before every chorus: new bars, chords that climb to the chorus and a part on every track.\n\nA verse that runs straight into its chorus gives the chorus nothing to arrive from. This opens an empty section of `bars` bars named Pre-chorus before every marker whose name starts with Chorus, Refrain or Hook, as `markers.insertSection` does, so everything from each one on moves later. A chorus at the very start of the song, one that follows another chorus, and one that already has a section whose name starts with Pre before it are left alone. Each pre-chorus gets chords of the key on the first clock that climb to the chord leading into the chorus, one a bar: `ii | IV | V | V` in a major key and `iv | VI | VII | V` in a minor one, or `IV | V` and `VI | V` for two bars (`chords` returns them as written). Then every track gets a part from those chords, as `clips.partsFromChords` does, in the song's own style or the `style` asked for; `clips` lists them in song order. One undo step. `markers.buildInto` on a chorus afterwards makes the last bar swell. The app has this on the timeline's menu as Add a pre-chorus before each chorus. Refused when no section is named for a chorus, when none of them can take a pre-chorus, when the first clock has no key there, or when the key's scale has no such chords.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Two bars into the chorus): {\"bars\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "bars": {
          "type": "integer",
          "enum": [
            2,
            4
          ],
          "default": 4,
          "description": "How long each pre-chorus is. Default 4."
        },
        "style": {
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
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_addSolo",
    "method": "markers.addSolo",
    "description": "Add a solo before the last chorus: a verse's worth of bars over the verse's chords, with another tune on the lead.\n\nAn instrumental turn before the song's last chorus. This opens an empty section named Solo before the marker `before` (left out: the last marker whose name starts with Chorus, Refrain or Hook), as long as the first section whose name starts with Verse, as `markers.insertSection` does, so everything from there on moves later. It writes that verse's chords over it bar for bar (`chords` returns them by name), and every track gets a part from those chords, as `clips.partsFromChords` does, in the song's own style or the `style` asked for. The track that would play the verse's tune again gets another tune instead (the `melody` part's `variation` 5), in a clip named Solo, so the solo is new over harmony the listener already knows. `clips` lists what was written. One undo step. The app has this on the timeline's menu as Add a solo before the last chorus. Refused when no section is named for a verse, when none is named for a chorus and no `before` is given, or when the first verse has no chord at the start of one of its bars.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "before": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the solo leads into. Left out: the last marker named Chorus, Refrain or Hook."
        },
        "style": {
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
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_solo",
    "method": "markers.solo",
    "description": "A track plays a solo in one section.\n\nWhat the track plays in the section is cut out at the section's edges and replaced by a tune over the section's chords, busier than the melody sketch's and in eighth notes, in a clip named Solo; everything outside the section stays as it is. With no `track` the one whose name says it carries the tune (lead, melody, solo, flute, vocal, voice) is taken, else the track that sits highest in the section. `variation` picks among eight tunes, so another call with another number gives another solo. `markers.addSolo` opens a new section for one instead, and `project.fromChart` does this for every section a chart calls Solo. Another track that was carrying a tune in the section (a clip named Melody or Solo) rests there, its clips muted as `markers.muteTrack` does; `rests` lists those tracks. One undo step. Refused when the marker starts no section, when no track that plays notes is there to take it, when the track has a clip in the section that is not MIDI, or when no chord sounds in the section.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The first track takes a solo over the verse): {\"id\":\"m1\",\"track\":\"drums\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track that plays the solo. Left out: the track named for the tune, else the highest part in the section."
        },
        "variation": {
          "type": "integer",
          "minimum": 0,
          "maximum": 7,
          "description": "Which of the eight tunes, 0 to 7. 5 when left out (the melody sketch uses 0)."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_muteTrack",
    "method": "markers.muteTrack",
    "description": "Silence one track over a section, or bring it back: drop the drums in the intro.\n\nA section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The track's clips that cross the section's edges are cut there, and its clips inside the section are muted (or, with `muted: false`, unmuted). The rest of the track plays as before, and nothing is removed, so the part can come back. One undo step; none when the clips were already so. Refused when the marker starts no section.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (No drums in the chorus): {\"id\":\"m1\",\"track\":\"drums\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track to silence in the section."
        },
        "muted": {
          "type": "boolean",
          "default": true,
          "description": "false brings the track back in the section. Default true."
        }
      },
      "required": [
        "id",
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_breakDown",
    "method": "markers.breakDown",
    "description": "Thin a section to its drums, its drums and bass, or everything but the drums, in one step.\n\nA breakdown, a drum intro or a verse without the kit, set up with one call instead of one `markers.muteTrack` a track. `keep` says which parts go on playing in the section: `drums` (trigger tracks and tracks with a Drum Machine), `rhythm` (the drums and the bass, which is the MIDI track with the lowest notes there, as `markers.sketchSong` tells it), `noDrums` (every part but the drums) or `all` (every track plays again). The other tracks' clips are cut at the section's edges and the pieces inside are muted; clips of the kept tracks that were muted there come back. Nothing is removed. One undo step; none when the section is already so. Refused when the marker starts no section, when `drums` or `rhythm` is asked and no drum track plays there, or when nothing would be left playing.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The chorus without its drums): {\"id\":\"m1\",\"keep\":\"noDrums\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "keep": {
          "type": "string",
          "enum": [
            "drums",
            "rhythm",
            "noDrums",
            "all"
          ],
          "description": "Which parts go on playing."
        }
      },
      "required": [
        "id",
        "keep"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_stagger",
    "method": "markers.stagger",
    "description": "Bring a section's tracks in one by one, or take them out one by one.\n\nAn intro or an outro in one call. The tracks playing in the section are put in order: the drums, then the bass (the MIDI track with the lowest notes there), then the rest from the top. The section's bars of the first clock are shared out evenly, a whole number of bars a step. With `in` the first track plays from the start and each next one is silent until its step; with `out` the last in that order leaves first and the first plays to the end. Clips are cut at those bar lines and the pieces are muted, as `markers.muteTrack` does; nothing is removed, so `markers.breakDown` with `all` brings every part back. One undo step. Refused when the marker starts no section, when fewer than two tracks play in it or when it is shorter than two bars.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The other part waits two bars for the kit): {\"id\":\"m1\",\"direction\":\"in\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "direction": {
          "type": "string",
          "enum": [
            "in",
            "out"
          ],
          "default": "in",
          "description": "`in` (the default) or `out`."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_drumFeel",
    "method": "markers.drumFeel",
    "description": "Put a section's drums in half time or double time, thin them to the kick and snare, or move the hats to the ride.\n\nA half-time chorus or a double-time last verse without rewriting the beat. On each drum track (trigger tracks and tracks with a Drum Machine) the clips are cut at the section's edges, and what they play inside it is changed: `half` spreads it over twice the time, so the first half of each clip fills the clip and the backbeat lands half as often; `double` plays it twice, each time in half the time. A clip written as a pattern keeps its text and gets a cycle twice or half as long; other clips are unlinked and become plain notes. `simple` thins the drums instead: only the kick, rim, snare and clap (notes 35 to 40) and a crash (49, 57) stay, the hats, rides and toms go, and a clip written as a pattern becomes plain notes; a clip that would fall silent or has nothing to lose is left alone, and `clips` is 0 with no undo step when that is all of them. `ride` moves the closed and pedal hi-hats (notes 42 and 44) to the ride cymbal (51) and leaves the rest, which lifts a chorus the way a drummer's right hand does; `clips` is 0 with no undo step when no hi-hat plays there. Both pass over a fill (a clip of a bar or less that runs up to the section's end) and a clip named Crash, so fills and crashes written before stay as they are. The tempo, the other tracks and the drums outside the section stay as they are. One undo step. Refused when the marker starts no section or no drum clip plays in it.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The chorus in half time): {\"id\":\"m1\",\"feel\":\"half\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "feel": {
          "type": "string",
          "enum": [
            "half",
            "double",
            "simple",
            "ride"
          ],
          "default": "half",
          "description": "`half` (the default), `double`, `simple` or `ride`."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_removeSection",
    "method": "markers.removeSection",
    "description": "Take a section out: the stretch from a marker to the next one, with the marker.\n\nA section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The stretch is taken out on every track and what came after moves earlier, as `project.deleteTime` does over that stretch (see it for what moves). The section's marker goes with it. One undo step. Refused when nothing comes after the marker.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Take the verse out): {\"id\":\"m1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_moveSection",
    "method": "markers.moveSection",
    "description": "Swap a section with the one after or before it.\n\nA section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The section changes places with the one after it (`later`) or before it (`earlier`), on every track, with its clips, automation, chords and key changes; what lies outside the two sections stays where it is. Both markers keep their ids; the clips of the section that ends up later are copies with new ids. One undo step. Refused when there is no section on that side.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Put the verse after the chorus): {\"id\":\"m1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "direction": {
          "type": "string",
          "enum": [
            "later",
            "earlier"
          ],
          "description": "Which neighbour to swap with. Default `later`."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_resizeSection",
    "method": "markers.resizeSection",
    "description": "Make a section twice or half as long.\n\nA section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. `double` repeats everything in the section straight after it, on every track, with its clips, automation, chords and key changes, and the section's marker stays, so the section is twice as long. `half` takes the second half out; the cut sits on the bar line of the first clock nearest the middle. What comes after the section moves later or earlier. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Play the verse twice): {\"id\":\"m1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "length": {
          "type": "string",
          "enum": [
            "double",
            "half"
          ],
          "description": "`double` (the default) or `half`."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_insertSection",
    "method": "markers.insertSection",
    "description": "Open an empty section before a marker.\n\nEverything from the marker on moves later by `bars` bars of the first clock, on every track, with clips, automation, chords, key changes and the markers after it, and a new marker starts the gap. Use it to make room for a bridge or a longer intro, then fill it. Tempo and meter changes stay where they are, as with `project.insertTime`. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Two bars for a bridge before the chorus): {\"before\":\"m2\",\"bars\":2,\"name\":\"Bridge\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "before": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the new section goes in front of."
        },
        "bars": {
          "type": "integer",
          "minimum": 1,
          "maximum": 64,
          "default": 4,
          "description": "How long the new section is. Default 4."
        },
        "name": {
          "type": "string",
          "maxLength": 200,
          "description": "The new marker's name. Default `Section`."
        }
      },
      "required": [
        "before"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_breakBefore",
    "method": "markers.breakBefore",
    "description": "Silence the last beat or bar before a marker, so its section lands harder.\n\nA break is the oldest trick for making a chorus hit: everything stops just before it. This clears the last bar (or, with `length` `beat`, the last beat) of the first clock before the marker. With `length` `stop` the last bar keeps its first beat and the rest of it is cleared, so everyone lands on beat one together and then leaves a gap (the undo step is then named \"Stop before a section\"). `tracks` picks what stops: `all` (the default), `drums` (only trigger tracks and tracks with the Drum Machine, so the band plays on without them) or `others` (everything but the drums, which play the bar alone). Clips are cut at the edges and what lies inside is removed, as `clips.clear` does, so reverb and delay tails still ring into the gap; automation and the marker stay. One undo step. `removed` is how many clips or pieces went: 0 when nothing played there, and then no undo step is taken.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A bar of silence before the chorus): {\"id\":\"m2\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the break leads into."
        },
        "length": {
          "type": "string",
          "enum": [
            "beat",
            "bar",
            "stop"
          ],
          "default": "bar",
          "description": "How much goes silent: the last `bar`, the last `beat`, or with `stop` the last bar after its first beat. Default bar."
        },
        "tracks": {
          "type": "string",
          "enum": [
            "all",
            "drums",
            "others"
          ],
          "default": "all",
          "description": "What stops. Default all."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_fillBefore",
    "method": "markers.fillBefore",
    "description": "Write a drum fill into the bar before a marker, or before every marker.\n\nThe drummer's way of announcing a section: the bar that ends at the marker, on a drum track, is replaced by a one-bar fill written as a pattern clip, so it can be edited as text afterwards (`clips.setPattern`). With no `id` every marker that is not at the start gets one and the fills take turns, so no two sections in a row start alike. A break or a stop is left alone then: where the drums were cut off within the two bars before a marker and none of their clips reaches its last beat (`markers.breakBefore` leaves it so), no fill is written, and `clips` can be empty; name the marker to write one there anyway. `track` is a trigger track or one with the Drum Machine; left out, the first such track is taken. What the track held in that bar is cleared first, as `tracks.clearTime` does; other tracks are untouched. One undo step. The app has this on a marker's menu as Add a drum fill before this section. Refused when there is no drum track, when `track` is not one, or when no marker has a bar before it.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A tom run into the chorus): {\"id\":\"m1\",\"fill\":\"tomRun\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the fill leads into. Left out: every marker after the start."
        },
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The drum track. Left out: the first trigger track or track with the Drum Machine."
        },
        "fill": {
          "type": "string",
          "enum": [
            "snareRoll",
            "tomRun",
            "buildUp",
            "lastBeat"
          ],
          "description": "Which fill. Left out: they take turns in this order."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_crash",
    "method": "markers.crash",
    "description": "Put a crash cymbal on the first beat of a section, or of every section.\n\nThe other half of announcing a section: after the fill, the crash. On a drum track the first beat after the marker gets a crash cymbal (note 49), and what the drums already played in that beat stays under it, in a one-beat clip named Crash; the rest of the track is untouched. With no `id` every marker gets one where the drums come in on that beat, so an intro without drums stays quiet, and a section that already starts with a crash is left alone: `clips` is then empty, `track` null and nothing changes. `track` is a trigger track or one with the Drum Machine; left out, the first such track is taken. One undo step. The app has this on a marker's menu as A crash cymbal on. Refused when there is no drum track, when `track` is not one, or when the one section named by `id` already starts with a crash. `markers.fillBefore` writes the fill that leads into it.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A crash where the chorus starts): {\"id\":\"m1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker whose section starts with the crash. Left out: every marker where the drums play on the first beat."
        },
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The drum track. Left out: the first trigger track or track with the Drum Machine."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_turnaround",
    "method": "markers.turnaround",
    "description": "Turn the bar before a section to the chord that pulls into it.\n\nThe harmony's way of setting a section up. The last bar of the first clock before the marker gets the dominant seventh of the chord the section starts on (the chord sounding at the marker, or on a clock without chords the tonic of the key there): G7 before a chorus that starts on C. Chords that were written inside that bar are replaced, the section's first chord is written at the marker when none starts there, and with `fit` (the default) the pitched parts playing in that bar have their notes moved onto the new chord, as `clocks.fitParts` does. One undo step. Refused when the marker is at the start, when the clock has neither chords nor a key, or when the bar already holds that dominant in any colour (G13 or G7b9 before C is left as it is).\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (G7 before a chorus on C): {\"id\":\"m1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "fit": {
          "type": "boolean",
          "default": true,
          "description": "Move the notes the parts play in that bar onto the new chord. Default true."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_setChords",
    "method": "markers.setChords",
    "description": "Give one section other chords, and move its parts onto them.\n\nTry a different progression under a chorus without touching the rest of the song. `chords` is written bar by bar, separated by `|`, by name (`C G | Am | F`) or by their place in the key at the marker (`I | V | vi | IV`, as `clocks.writeChords` reads them). It is repeated to fill the section's bars on the first clock and cut where the section ends, replacing the chords that were there; the chords before and after stay. With `fit` (the default) the notes the pitched parts play in the section are moved onto the new chords, as `clocks.fitParts` does, so the bass, the chords and the tune follow; drums are left. One undo step (\"Section chords\"). `chords` in the result is every bar as written. The app has this on a marker's menu as Other chords for this section, with progressions of the key to pick from. Refused when the marker starts no section, the section is shorter than a bar, or the text is not chords (places in a key need a key).\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A chorus on IV I V vi): {\"id\":\"m1\",\"chords\":\"IV | I | V | vi\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "chords": {
          "type": "string",
          "minLength": 1,
          "maxLength": 2000,
          "description": "The progression, bar by bar. It repeats until the section is full."
        },
        "fit": {
          "type": "boolean",
          "default": true,
          "description": "Move the notes the pitched parts play in the section onto the new chords. Default true."
        }
      },
      "required": [
        "id",
        "chords"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_pickup",
    "method": "markers.pickup",
    "description": "Lead one track into a section: three notes that walk up to its first note there.\n\nA pickup is the few notes a player adds before the bar line so a section does not start cold. The track gets three eighth notes in the last beat and a half before the marker, walking up the scale into the first note it plays in the section (the top note when it starts on a chord; the note must start within the section's first bar). The scale is the key at the marker, or on a clock without a key the major or minor scale of the chord sounding there. What the track played in that beat and a half is cut away, and the notes go in a new clip named \"Pickup\", a little softer than the note they lead to. One undo step. Refused for a track that is not a pitched MIDI track, when the track plays nothing in the section's first bar, when there is no room before the marker, and when the clock has neither a key nor chords.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Walk up to the chorus's first note): {\"id\":\"m1\",\"track\":\"drums\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The pitched MIDI track that plays the pickup."
        }
      },
      "required": [
        "id",
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_buildInto",
    "method": "markers.buildInto",
    "description": "Make the bars before a marker grow louder, so its section arrives on a build.\n\nThe opposite of a break: the music swells into the section. The notes in the last `bars` bars (1 to 4, default 1) of the first clock before the marker get louder as the marker comes closer, from 55 percent of their velocity at the start of the stretch to 110 percent just before the marker. MIDI clips there are cut at the stretch's edges and a linked piece is unlinked, so the same clip elsewhere stays as it was; clips written as a pattern and audio clips are left alone. One undo step. `notes` is how many notes changed: 0 when no notes play there, and then no undo step is taken. Calling it again deepens the build.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The bar before the chorus grows louder): {\"id\":\"m2\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the build leads into."
        },
        "bars": {
          "type": "integer",
          "minimum": 1,
          "maximum": 4,
          "default": 1,
          "description": "How many bars the build takes. Default 1."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_scaleVelocities",
    "method": "markers.scaleVelocities",
    "description": "Make a whole section play softer or louder.\n\nDynamics by section: a verse that sits under its chorus, a last chorus that lifts. Every note in the section (from the marker to the next one, or to the end of the last clip) has its velocity multiplied by `factor`, kept between 0.02 and 1: 0.8 is a little softer, 0.6 much softer, 1.25 louder. MIDI clips are cut at the section's edges and a linked piece is unlinked, so the same clip in another section stays as it was; clips written as a pattern and audio clips are left alone (for those, use `markers.fadeSection` or a gain lane). One undo step. `notes` is how many notes changed: 0 when no notes play there, and then no undo step is taken. For a swell over a bar or two, see `markers.buildInto`.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The verse plays softer): {\"id\":\"m1\",\"factor\":0.8}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "factor": {
          "type": "number",
          "minimum": 0.25,
          "maximum": 2,
          "description": "What each velocity is multiplied by: under 1 softer, over 1 louder."
        }
      },
      "required": [
        "id",
        "factor"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_doubleOctave",
    "method": "markers.doubleOctave",
    "description": "Double a section's parts an octave up.\n\nA chorus that should sound bigger than the verse before it, without adding a track: every note the chosen parts play in the section gets a copy an octave above, at four fifths of its velocity. A note that already has its octave above at the same moment, or is itself the upper note of such a pair, is left alone, so calling again adds nothing. Clips are cut at the section's edges and unlinked; clips written as a pattern and looped clips stay as they are. One undo step. `notes` is how many were added: 0 when there was nothing to double, and then no undo step is taken. Refused when the marker starts no section or a named track is a drum track or holds no MIDI.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The verse's notes get their octave above): {\"id\":\"m1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "tracks": {
          "type": "array",
          "minItems": 1,
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track's id, such as \"drums\"."
          },
          "description": "Only these tracks are doubled. Left out, every pitched MIDI track whose notes in the section average C3 (48) or higher, so the bass stays single."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_swapParts",
    "method": "markers.swapParts",
    "description": "Two tracks trade what they play in one section.\n\nThe keys take the guitar's line for the bridge and the guitar takes the keys' part: both tracks' clips are cut at the section's edges and the pieces inside change tracks, while everything outside the section stays where it is. A track with nothing in the section simply receives the other one's part. `tracks.swapClips` does the same over the whole song. One undo step. `clips` is how many clips changed tracks. Refused when the marker starts no section, when the tracks do not hold MIDI or follow different clocks, when one is a drum track and the other plays notes, or when neither has a clip in the section.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A new keys track takes the first track's line for the verse): {\"id\":\"m1\",\"track\":\"drums\",\"with\":\"t3\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "One of the two tracks."
        },
        "with": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track it trades with."
        }
      },
      "required": [
        "id",
        "track",
        "with"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_turnChords",
    "method": "markers.turnChords",
    "description": "Play a section's chords in another shape.\n\nA second verse that should not sound like the first, with the harmony unchanged: the chords the chosen parts play in the section are turned as `clips.turnChords` does. `up` and `down` move each chord one inversion (the lowest note goes up an octave, or the highest comes down), `open` spreads each chord by dropping its second note from the top an octave, `close` brings each back within an octave, and `smooth` moves each chord the least from the one before it. Single notes are not chords and stay, so a bass line or a melody is untouched. Clips are cut at the section's edges and unlinked; clips written as a pattern and looped clips stay as they are. One undo step. `notes` is how many moved: 0 when no chord plays in the section, and then no undo step is taken. Refused when the marker starts no section or a named track is a drum track or holds no MIDI.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (The verse's chord one inversion higher): {\"id\":\"m1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "direction": {
          "type": "string",
          "enum": [
            "up",
            "down",
            "smooth",
            "open",
            "close"
          ],
          "default": "up",
          "description": "`up`, `down`, `smooth`, `open` or `close`. Default `up`."
        },
        "tracks": {
          "type": "array",
          "minItems": 1,
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track's id, such as \"drums\"."
          },
          "description": "Only these tracks. Left out, every pitched MIDI track."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_sketchSong",
    "method": "markers.sketchSong",
    "description": "Turn one section into the sketch of a whole song.\n\nStart from a loop with every part playing, marked as a section. Five copies follow it and the six sections are named Intro, Verse, Chorus, Breakdown, Chorus and Outro, with parts sitting out: no drums and no bass in the intro, no lead in the verse, no drums and no lead in the breakdown, no drums in the outro. A part sits out by having its clips in that section muted, the way `markers.muteTrack` does it, so `markers.muteTrack` brings it back or sends another out. Drums are trigger tracks and tracks with a Drum Machine; the bass is the MIDI track with the lowest notes and the lead the one with the highest, when enough other parts remain. A section is never left silent. That is the form `song`. `long` gives eight sections (Intro, Verse, Chorus, Verse, Chorus, Bridge, Chorus, Outro; the bridge plays without drums or lead) and `dance` seven (Intro, Build, Drop, Break, Build, Drop, Outro), where the bass waits for each drop, the lead joins in the builds and the break has no drums. What came after the section moves later. Refused when fewer than two tracks have clips in the section. One undo step. With `sections` the layout is your own: one copy of the section per name, in order (`[\"Intro\", \"Verse\", \"Pre-chorus\", \"Chorus\", \"Solo\", \"Chorus\", \"Outro\"]`), with parts sitting out by the word each name starts with (Intro, Verse, Breakdown, Bridge, Break, Build, Pre, Outro, Ending, as `markers.arrangeByName` reads them); any other name, such as Chorus or Solo, keeps every part, and sections of one name share a colour. When the clock has a key and the section has chords, a section named Pre-chorus takes chords that climb to the one leading home (ii, IV, V, V in a major key) and a Bridge the bridge's (vi, IV, ii, V), with the parts moved onto them as `markers.setChords` does, and in a section named Solo the lead plays a tune of its own as `markers.solo` writes it; the stock forms follow the same rule. In the app this is A form of your own on the same menu.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A loop becomes six sections): {\"id\":\"m1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker the section starts at."
        },
        "form": {
          "type": "string",
          "enum": [
            "song",
            "long",
            "dance"
          ],
          "default": "song",
          "description": "The layout of the song. Default song."
        },
        "sections": {
          "type": "array",
          "minItems": 2,
          "maxItems": 24,
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 60
          },
          "description": "A layout of your own in place of `form`: the names of the sections in order, 2 to 24 of them. Parts sit out by the word each name starts with, as `markers.arrangeByName` reads them."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_arrangeByName",
    "method": "markers.arrangeByName",
    "description": "Let parts sit out in each section by what the section is called.\n\nFor a song whose parts all play from start to end (a chart written with `clocks.writeChart` and a part on every track from `clips.partsFromChords`): the sections' names say who sits out where, as `markers.sketchSong` arranges its sections. A section whose marker's name starts with one of these words, in any case, loses parts: Intro has no drums and no bass; Verse has no lead; Breakdown, Bridge and Break have no drums and no lead; Build and Pre (as in Pre-chorus) have no bass; Outro and Ending have no drums. Chorus, Hook, Drop, Refrain and names it does not know keep everything. The parts are told over the whole song: the drum tracks, the pitched MIDI track with the lowest notes (a mean under C3) as the bass, and the one with the highest as the lead, when a third pitched part is left to carry a verse. A part's clips are cut at the section's edges and muted there, as `markers.muteTrack` does, so nothing is removed. Parts are only taken out, never brought back, and a section is never left silent, so calling it again changes nothing. One undo step; none when nothing changes. Refused with 1004 when no marker with a name starts a section or fewer than two tracks play.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_dynamicsByName",
    "method": "markers.dynamicsByName",
    "description": "Set how hard each section plays by what the section is called.\n\nA song whose every section is played at one strength sounds flat however it is arranged. This reads the section names (the word each starts with, in any case) and sets the note velocities to match: the choruses are the measure, as is any section whose name says nothing (a Chorus, Refrain, Hook or Drop is never changed), a Pre-chorus or Build plays at 0.9 of them, a Verse at 0.82, a Bridge at 0.78, an Intro, Outro or Ending at 0.75 and a Breakdown or Break at 0.72. Each such section's notes are scaled by one `gain`, so the accents inside it keep their shape, as `markers.scaleVelocities` does for one section. A section already within a few percent of its level is left alone, so calling it again changes nothing: `notes` is then 0 and no undo step is made. Only plain notes move: clips written as a pattern stay as they are, and so do audio clips. One undo step. The app has this on the timeline's menu as Play the sections softer or louder by their names. Refused when no section name has a level below the chorus's, or when no section at full level holds notes to measure against. `markers.arrangeByName` is the companion that lets parts sit out.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "markers_varyByName",
    "method": "markers.varyByName",
    "description": "Set the verses and the last chorus apart by their names.\n\nParts written from a chart play every verse alike and every chorus alike. This uses the section tools in one step, going by the names of the markers: every section named Verse has its drums thinned to the kick and snare (`simpleDrums`, as `markers.drumFeel` with `simple`); a later Verse whose pitched parts play note for note what the first Verse plays has its chords turned an inversion higher (`turnedChords`, as `markers.turnChords`); every section named Chorus, Refrain or Hook has its hi-hats moved to the ride cymbal (`rideCymbal`, as `markers.drumFeel` with `ride`); and when two or more sections are so named, the last of them gets a stop in the bar before it (`stop`, as `markers.breakBefore` with `stop`) and its parts doubled an octave up (`doubled`, as `markers.doubleOctave`). `sections` lists each change made, in order. Calling it again finds nothing left to do: `sections` is then empty and no undo step is taken. One undo step otherwise. Refused when no section is named for a verse or a chorus.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_controls",
    "method": "mixer.controls",
    "description": "List a strip's controls: its faders, knobs and toggles, with their units and values.\n\nAudio and MIDI tracks have gain (dB), pan, mute, solo and a knob per send in use; buses and master gain, pan and mute; VCA groups gain and mute. An extension's track kind declares its own list, and any parameter can be pinned.\n\nCan fail with: 1001 Not found.\n\nExample (A synth track's controls): {\"strip\":\"bells\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The strip."
        }
      },
      "required": [
        "strip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_setControl",
    "method": "mixer.setControl",
    "description": "Move a control. Follows link groups; undoable; values outside the range are clamped.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Pull the bells down to half): {\"strip\":\"bells\",\"control\":\"gain\",\"value\":0.5}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The strip."
        },
        "control": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The control's id, from mixer.controls."
        },
        "value": {
          "type": "number",
          "description": "The new value, in the control's range (toggles: min or max)."
        }
      },
      "required": [
        "strip",
        "control",
        "value"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_pinControl",
    "method": "mixer.pinControl",
    "description": "Add a control to a strip: a knob for any parameter of its instruments and effects, or any target.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Put the synth's tone on the strip): {\"strip\":\"bells\",\"control\":{\"target\":\"param:0:tone\"}}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The strip."
        },
        "control": {
          "type": "object",
          "required": [
            "target"
          ],
          "additionalProperties": false,
          "description": "The control.",
          "properties": {
            "id": {
              "type": "string",
              "maxLength": 200,
              "description": "Unique on the strip; default the target."
            },
            "label": {
              "type": "string",
              "maxLength": 200
            },
            "kind": {
              "type": "string",
              "enum": [
                "fader",
                "knob",
                "toggle",
                "meter"
              ],
              "description": "meter is for a readout:SLOT:ID target and is set for you: it shows a value and cannot be moved. A meter's value is in the readout's own unit (its dB is already dB, not a gain)."
            },
            "unit": {
              "type": "string",
              "maxLength": 20,
              "description": "dB (the value is a linear gain, shown in dB, unless plain is true), %, Hz, rpm, ... or empty."
            },
            "plain": {
              "type": "boolean",
              "description": "With unit dB: the value already is the number of dB (a compressor's threshold), not a linear gain. Set for you when a pinned parameter is in dB."
            },
            "min": {
              "type": "number"
            },
            "max": {
              "type": "number"
            },
            "default": {
              "type": "number"
            },
            "mid": {
              "type": "number",
              "description": "The value at the middle of the travel, for skewed ranges."
            },
            "target": {
              "type": "string",
              "minLength": 1,
              "maxLength": 300,
              "description": "What it moves: gain, pan, mute, solo, send:N, param:SLOT:ID, midifx:INDEX:ID (a parameter of the MIDI effect at that place in the track's chain; it follows the effect when the chain changes), mod:ID:SETTING (a setting of one of the strip's own modulators, such as an LFO's rate: mod:m1:rate; it goes when the modulator is removed), bypass:SLOT, mix:SLOT, port:PORT:NAME (an extension's output port) or value:NAME (a value kept for the strip). readout:SLOT:ID shows one of the readouts of the device in that slot (see mixer.readouts) as a meter on the strip, for example a compressor's gain reduction; label, unit and range come from the readout."
            },
            "main": {
              "type": "boolean",
              "description": "The strip's main fader."
            }
          }
        }
      },
      "required": [
        "strip",
        "control"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_unpinControl",
    "method": "mixer.unpinControl",
    "description": "Remove a pinned control.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Take the tone knob off again): {\"strip\":\"bells\",\"control\":\"param:0:tone\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The strip."
        },
        "control": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The control's id, from mixer.controls."
        }
      },
      "required": [
        "strip",
        "control"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_declareControls",
    "method": "mixer.declareControls",
    "description": "Give a track its own controls, replacing the built-in ones: what an extension's track kind uses.\n\nValues of port: and value: targets are kept with the project and handed to the extension that owns the port. Not undoable; the declaring extension sets them again when it starts.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A light: intensity in percent): {\"strip\":\"bells\",\"controls\":[{\"id\":\"intensity\",\"label\":\"Intensity\",\"kind\":\"fader\",\"unit\":\"%\",\"min\":0,\"max\":100,\"target\":\"port:dmx:1\"}]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The strip."
        },
        "controls": {
          "type": "array",
          "items": {
            "type": "object",
            "required": [
              "target"
            ],
            "additionalProperties": false,
            "description": "A control to add to a strip. Only target is needed for a parameter or a readout: range and label come from it.",
            "properties": {
              "id": {
                "type": "string",
                "maxLength": 200,
                "description": "Unique on the strip; default the target."
              },
              "label": {
                "type": "string",
                "maxLength": 200
              },
              "kind": {
                "type": "string",
                "enum": [
                  "fader",
                  "knob",
                  "toggle",
                  "meter"
                ],
                "description": "meter is for a readout:SLOT:ID target and is set for you: it shows a value and cannot be moved. A meter's value is in the readout's own unit (its dB is already dB, not a gain)."
              },
              "unit": {
                "type": "string",
                "maxLength": 20,
                "description": "dB (the value is a linear gain, shown in dB, unless plain is true), %, Hz, rpm, ... or empty."
              },
              "plain": {
                "type": "boolean",
                "description": "With unit dB: the value already is the number of dB (a compressor's threshold), not a linear gain. Set for you when a pinned parameter is in dB."
              },
              "min": {
                "type": "number"
              },
              "max": {
                "type": "number"
              },
              "default": {
                "type": "number"
              },
              "mid": {
                "type": "number",
                "description": "The value at the middle of the travel, for skewed ranges."
              },
              "target": {
                "type": "string",
                "minLength": 1,
                "maxLength": 300,
                "description": "What it moves: gain, pan, mute, solo, send:N, param:SLOT:ID, midifx:INDEX:ID (a parameter of the MIDI effect at that place in the track's chain; it follows the effect when the chain changes), mod:ID:SETTING (a setting of one of the strip's own modulators, such as an LFO's rate: mod:m1:rate; it goes when the modulator is removed), bypass:SLOT, mix:SLOT, port:PORT:NAME (an extension's output port) or value:NAME (a value kept for the strip). readout:SLOT:ID shows one of the readouts of the device in that slot (see mixer.readouts) as a meter on the strip, for example a compressor's gain reduction; label, unit and range come from the readout."
              },
              "main": {
                "type": "boolean",
                "description": "The strip's main fader."
              }
            }
          },
          "maxItems": 64,
          "description": "The controls, first fader is the main one unless one says main."
        }
      },
      "required": [
        "strip",
        "controls"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_groups",
    "method": "mixer.groups",
    "description": "List every group, parents before their children.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_addGroup",
    "method": "mixer.addGroup",
    "description": "Group tracks and groups: a new group goes where its members went (if they agree, else into the main group) and they move into it.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (A drum group): {\"name\":\"Drums\",\"members\":[\"drums\",\"bells\"]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "name": {
          "type": "string",
          "maxLength": 200,
          "description": "Shown on its strip."
        },
        "kind": {
          "type": "string",
          "enum": [
            "sum",
            "vca",
            "link"
          ],
          "description": "sum (default): the children's audio runs through the group's effects and fader. vca: no audio of its own; its fader scales the children. link: a vca group with link on, so the children move together."
        },
        "members": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track id or a group id. \"master\" names the main group."
          },
          "description": "Tracks and groups to put in it."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_updateGroup",
    "method": "mixer.updateGroup",
    "description": "Change a group: name, kind, link, members, where it goes, its port, fader, pan, mute, intensity and colour.\n\nMembers not listed move out to where the group goes; listed ones move in.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Pull a group down): {\"group\":\"g1\",\"gain\":0.5}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "group": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The group."
        },
        "name": {
          "type": "string",
          "maxLength": 200,
          "description": "New name."
        },
        "members": {
          "type": "array",
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 64,
            "description": "A track id or a group id. \"master\" names the main group."
          },
          "description": "Its children: listed strips move in, others move out to where the group goes."
        },
        "gain": {
          "type": "number",
          "minimum": 0,
          "maximum": 4,
          "description": "Fader, linear 0 to 4."
        },
        "muted": {
          "type": "boolean",
          "description": "Mute the group (and so everything inside)."
        },
        "colour": {
          "type": "integer",
          "minimum": 0,
          "maximum": 5,
          "description": "0 to 5."
        },
        "kind": {
          "type": "string",
          "enum": [
            "sum",
            "vca"
          ],
          "description": "sum or vca."
        },
        "link": {
          "type": "boolean",
          "description": "Children move together."
        },
        "output": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "Where it goes."
        },
        "port": {
          "type": "string",
          "maxLength": 200,
          "description": "Signal port for signal tracks inside that have none; empty for none."
        },
        "pan": {
          "type": "number",
          "minimum": -1,
          "maximum": 1,
          "description": "-1 to 1 (sum groups)."
        },
        "intensity": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "description": "0 to 1: scales the level lanes of signal tracks inside."
        }
      },
      "required": [
        "group"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_duplicateGroup",
    "method": "mixer.duplicateGroup",
    "description": "Make a second copy of a group with everything inside it.\n\nThe copy holds a copy of every track in the group, with its clips, sounds, settings, sends and automation, and of every group nested in it. It goes where the original goes. Names get the next free number (`Drums 2`), and the copied tracks sit after the group's last track. Clips are copies with ids of their own. One undo step. Use it to try another arrangement of a whole section of the band, or to layer a second set of the same parts.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1005 Limit reached; 1010 Show-safe mode is on.\n\nExample (A second drum group): {\"group\":\"g1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "group": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The group."
        },
        "clips": {
          "type": "boolean",
          "description": "False for the same tracks with no clips. Default true."
        }
      },
      "required": [
        "group"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_removeGroup",
    "method": "mixer.removeGroup",
    "description": "Remove a group: its children move to where it went; sends to it turn off.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Remove a group): {\"group\":\"g1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "group": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The group."
        }
      },
      "required": [
        "group"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_learn",
    "method": "mixer.learn",
    "description": "Learn: the next MIDI control change or OSC message Signalbox receives will move this control. No strip cancels.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Learn the bells' fader): {\"strip\":\"bells\",\"control\":\"gain\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The strip; leave out to cancel learning."
        },
        "control": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The control's id, from mixer.controls."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_oscControl",
    "method": "mixer.oscControl",
    "description": "Move the control that has learned an OSC address, or teach the address to the control that is waiting to learn.\n\nOSC learn. Any OSC message Signalbox receives at an address that is not one of its own (so not under `/signalbox/`) arrives here with its first number as the value: a fader on a phone or tablet layout sends `/1/fader1 0.5`, say. While a control is waiting to learn (`mixer.learn`, or MIDI learn in the app) the address becomes its source, in place of any MIDI controller it had. After that a value from 0 to 1 moves the control over its whole range, and a toggle is on from 0.5 up. Learned addresses are saved with the project, show as `osc /1/fader1` in `mixer.controls`, and `mixer.unlearn` forgets them. Call this method directly to move learned controls from an extension.\n\nExample (A fader nothing has learned yet): {\"address\":\"/1/fader1\",\"value\":0.5}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "address": {
          "type": "string",
          "minLength": 2,
          "maxLength": 200,
          "description": "The OSC address, starting with a slash."
        },
        "value": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "default": 1,
          "description": "Where the fader is, from 0 to 1. A button sends 1 for down and 0 for up."
        }
      },
      "required": [
        "address"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_unlearn",
    "method": "mixer.unlearn",
    "description": "Forget the MIDI control learned for a control.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The strip."
        },
        "control": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The control's id, from mixer.controls."
        }
      },
      "required": [
        "strip",
        "control"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_meters",
    "method": "mixer.meters",
    "description": "Read every strip's meters, each sum group's loudness and the mix outputs' loudness.\n\nPoll it 10 to 30 times a second for a live display. Levels are dBFS; loudness is LUFS. Sum groups carry a loudness object (vca groups have no audio of their own); loudness is the mix outputs'.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_resetMeters",
    "method": "mixer.resetMeters",
    "description": "Clear the clip lights and start the loudness measurements again: every one, or one strip's.\n\nCan fail with: 1001 Not found.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "Only this one: \"mix\" for the mix outputs, or a sum group's id. Leave out for every meter."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_loudness",
    "method": "mixer.loudness",
    "description": "Read the full loudness meter of the mix outputs or of a sum group.\n\nIntegrated loudness, loudness range and the maxima count from the last mixer.resetMeters for that strip (or for every strip). Tracks and vca groups have no loudness meter.\n\nCan fail with: 1001 Not found.\n\nExample (The main group before playing): {\"strip\":\"main\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "\"mix\" (the default) for the mix outputs, or a sum group's id (\"master\" is the main group)."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_spectrum",
    "method": "mixer.spectrum",
    "description": "Read the spectrum of the mix outputs, a sum group or a track, now.\n\nHow much of each pitch range is in the signal over the last 4096 samples (85 ms at 48 kHz): one level per band, in dBFS, with the bands spaced evenly in pitch from 20 Hz to 20 kHz. Each band reads its strongest frequency, so a full-scale sine reads 0 and silence -120. Read it a few times a second to draw an analyzer. A track's spectrum is taken after its effects and before its fader, so it does not move with the volume. Vca groups have no spectrum.\n\nCan fail with: 1001 Not found.\n\nExample (Eight bands of the main group before playing): {\"strip\":\"main\",\"bands\":8}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "\"mix\" (the default) for the mix outputs, a sum group's id or a track's id."
        },
        "bands": {
          "type": "integer",
          "default": 64,
          "description": "How many bands, 8 to 256 (other values are brought into that range)."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_setSlotBypass",
    "method": "mixer.setSlotBypass",
    "description": "Bypass a slot, or bring it back.\n\nA bypassed effect passes its input through and is not run; a bypassed instrument goes silent. The change glides over about 10 ms. Undoable.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Bypass the bells' instrument): {\"strip\":\"bells\",\"slot\":0,\"bypass\":true}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track, bus or \"master\"."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "Track slots 0 (instrument) and up, bus slots 0 and up."
        },
        "bypass": {
          "type": "boolean",
          "description": "True to bypass."
        }
      },
      "required": [
        "strip",
        "slot",
        "bypass"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_setSlotMix",
    "method": "mixer.setSlotMix",
    "description": "Set how much of a slot's effect to hear (wet/dry).\n\nGlides over about 10 ms. Has no effect on an instrument slot. Undoable.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Half wet on the first insert): {\"strip\":\"bells\",\"slot\":1,\"mix\":0.5}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track, bus or \"master\"."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "Track slots 0 (instrument) and up, bus slots 0 and up."
        },
        "mix": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "description": "0 (dry: the effect's input) to 1 (wet: its output, the default)."
        }
      },
      "required": [
        "strip",
        "slot",
        "mix"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_setSlotSidechain",
    "method": "mixer.setSlotSidechain",
    "description": "Make a slot's effect listen to another track or to an audio input (sidechain).\n\nConnects the key input of the device in a slot (a compressor, a gate, any effect that takes a key) to a track: the device then reacts to that track's signal instead of its own, so a bass can duck under a kick or music under a voice. The key is the source track after its own effects and before its fader, so a muted track still works as a key. An empty source disconnects it. Strip.slotTakesSidechain says which slots hold a device that listens to a key; the setting is kept on any slot. A source is a track, a group that sums its tracks, or a hardware audio input written `in:1` up to `in:32`. A group keys with everything inside it after the group's own effects and before its fader (all the drums at once); a track hears a group one audio block late, a few milliseconds. What comes in on an input keys the device directly, with no track needed, so a talk microphone can duck the music (an input the audio device does not have is silence). A VCA group has no audio and is refused; removing a group disconnects what listened to it. A track cannot listen to itself, and a loop of tracks listening to each other is refused. Undoable.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (The bells' first insert listens to the drums): {\"strip\":\"bells\",\"slot\":1,\"source\":\"drums\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track, bus or \"master\"."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "Track slots 0 (instrument) and up, bus slots 0 and up."
        },
        "source": {
          "type": "string",
          "description": "The id of the track to listen to, \"in:N\" for audio input N, or \"\" for none."
        }
      },
      "required": [
        "strip",
        "slot",
        "source"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_moveSlot",
    "method": "mixer.moveSlot",
    "description": "Move an effect to another position in a strip's chain.\n\nTrack inserts are slots 1 and up (the instrument in slot 0 stays put); bus and master slots are 0 and up. Bypass, mix, parameter values, automation and pinned controls move with their effect. The effects that move are reloaded. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Move the first insert to the end): {\"strip\":\"bells\",\"from\":1,\"to\":4}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track, bus or \"master\"."
        },
        "from": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot to move."
        },
        "to": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "Where it goes; the slots between shift over."
        }
      },
      "required": [
        "strip",
        "from",
        "to"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_removeSlot",
    "method": "mixer.removeSlot",
    "description": "Take a slot out of a strip's effect chain.\n\nThe slots after it shift down one, with their bypass, mix, parameter values, automation and pinned controls; automation and controls of the removed effect go with it. Those effects keep running without a reload. A chain never gets shorter than the default (track slots 0 to 4, bus slots 0 to 3): an empty slot is added at the end instead. The instrument (track slot 0) can only be emptied with slots.set. Undoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Remove the first insert): {\"strip\":\"bells\",\"slot\":1}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track, bus or \"master\"."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot to take out: 1 and up on tracks, 0 and up on buses."
        }
      },
      "required": [
        "strip",
        "slot"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_modulatorTypes",
    "method": "mixer.modulatorTypes",
    "description": "List the modulator types and the settings each has.\n\nThe same types run inside racks (racks.set) and on strips (mixer.setModulators).",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_modulators",
    "method": "mixer.modulators",
    "description": "Read the modulators of a track or group.\n\nModulators move a strip's gain, pan, sends and any parameter of its devices by themselves: an LFO on a filter cutoff, an envelope from the notes on a plugin's drive, a follower that ducks one track under another, a light show's curve lane opening a reverb send. They run with the audio, once per block, and add to the hand-set or automated value without changing it. See docs/MODULATION.md.\n\nCan fail with: 1001 Not found.\n\nExample (A track with none): {\"strip\":\"bells\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track or group."
        }
      },
      "required": [
        "strip"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_setModulators",
    "method": "mixer.setModulators",
    "description": "Replace the modulators of a track or group.\n\nSets the whole list (at most 16). A modulator without an id is new and gets one. Settings a type does not have are dropped and the rest kept in range; routes with amount 0 are dropped. Undoable.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (A slow LFO on the pan and an envelope on the gain): {\"strip\":\"bells\",\"modulators\":[{\"type\":\"lfo\",\"settings\":{\"sync\":0,\"rate\":0.5},\"routes\":[{\"target\":\"pan\",\"amount\":0.6}]},{\"type\":\"envelope\",\"routes\":[{\"target\":\"gain\",\"amount\":0.5}]}]}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track or group."
        },
        "modulators": {
          "type": "array",
          "maxItems": 16,
          "items": {
            "type": "object",
            "required": [
              "type"
            ],
            "additionalProperties": false,
            "properties": {
              "id": {
                "type": "string",
                "description": "\"m1\", \"m2\", ...; never reused on the strip. Leave it out of mixer.setModulators for a new modulator."
              },
              "type": {
                "type": "string",
                "enum": [
                  "lfo",
                  "random",
                  "steps",
                  "envelope",
                  "follower",
                  "signal"
                ],
                "description": "lfo: a repeating shape. random: a new value every cycle. steps: a step sequencer on the strip's clock. envelope: attack, decay, sustain, release from the track's notes. follower: the level of a track or group. signal: a 0 to 1 input, set by hand or following a signal track's curve lane."
              },
              "name": {
                "type": "string",
                "description": "Shown in place of the type and number."
              },
              "steps": {
                "type": "integer",
                "minimum": 1,
                "maximum": 32,
                "description": "steps: how many."
              },
              "settings": {
                "type": "object",
                "additionalProperties": {
                  "type": "number"
                },
                "description": "Settings that differ from their defaults, by id; mixer.modulatorTypes lists each type's settings with ranges and defaults. Every type has on (0 or 1) and depth (0 to 1)."
              },
              "source": {
                "type": "string",
                "description": "follower: the id of the track or group it listens to (\"\" or left out: its own strip). signal: \"TRACK:LANE\", a curve lane of a signal track to follow (left out: the value setting)."
              },
              "routes": {
                "type": "array",
                "items": {
                  "type": "object",
                  "required": [
                    "target",
                    "amount"
                  ],
                  "additionalProperties": false,
                  "properties": {
                    "target": {
                      "type": "string",
                      "description": "What it moves: \"gain\", \"pan\", \"send:N\" (N 0 to 3, tracks only), \"param:SLOT:ID\" (a parameter of the device in a slot, as in mixer.parameters) or \"intensity:GROUP\" (the intensity of a group of lights or other signal tracks, from a modulator on any track or sum group: sound-reactive lights)."
                    },
                    "amount": {
                      "type": "number",
                      "minimum": -1,
                      "maximum": 1,
                      "description": "How far, -1 to 1. Gain and sends are scaled by 1 + output x amount; pan is shifted by output x amount; a parameter is shifted by output x amount x its range."
                    }
                  }
                },
                "description": "What it moves. One route per target."
              }
            }
          },
          "description": "The modulators, in order."
        }
      },
      "required": [
        "strip",
        "modulators"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_addModulator",
    "method": "mixer.addModulator",
    "description": "Add a modulator to a track or group.\n\nAdds one with default settings and no routes; point it at something with mixer.routeModulator. The result's id is the new modulator's. Undoable.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (An LFO on the bells): {\"strip\":\"bells\",\"type\":\"lfo\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track or group."
        },
        "type": {
          "type": "string",
          "description": "lfo, random, steps, envelope, follower or signal."
        },
        "name": {
          "type": "string",
          "description": "A name to show."
        },
        "source": {
          "type": "string",
          "description": "follower: the track or group to listen to. signal: \"TRACK:LANE\" to follow."
        }
      },
      "required": [
        "strip",
        "type"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_removeModulator",
    "method": "mixer.removeModulator",
    "description": "Remove a modulator.\n\nWhat it moved goes back to where each control sits. Undoable.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Remove the LFO): {\"strip\":\"bells\",\"id\":\"m1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track or group."
        },
        "id": {
          "type": "string",
          "description": "The modulator's id, as in mixer.modulators."
        }
      },
      "required": [
        "strip",
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_setModulatorSetting",
    "method": "mixer.setModulatorSetting",
    "description": "Change one setting of a modulator.\n\nLike turning a device's knob: takes effect at once and is not an undo step of its own. mixer.modulatorTypes lists the settings.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Two cycles a second): {\"strip\":\"bells\",\"id\":\"m1\",\"setting\":\"rate\",\"value\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track or group."
        },
        "id": {
          "type": "string",
          "description": "The modulator's id, as in mixer.modulators."
        },
        "setting": {
          "type": "string",
          "description": "The setting's id: on, depth, rate, division, shape, s1..."
        },
        "value": {
          "type": "number",
          "description": "Kept within the setting's range."
        }
      },
      "required": [
        "strip",
        "id",
        "setting",
        "value"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_routeModulator",
    "method": "mixer.routeModulator",
    "description": "Point a modulator at a control, or change how far it moves it.\n\nAdds or changes the route from a modulator to a target with an amount from -1 to 1; amount 0 takes the route away. A parameter target must exist on the strip now. Undoable.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (The LFO moves the pan): {\"strip\":\"bells\",\"id\":\"m1\",\"target\":\"pan\",\"amount\":0.5}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track or group."
        },
        "id": {
          "type": "string",
          "description": "The modulator's id, as in mixer.modulators."
        },
        "target": {
          "type": "string",
          "description": "gain, pan, send:N, param:SLOT:ID or intensity:GROUP."
        },
        "amount": {
          "type": "number",
          "minimum": -1,
          "maximum": 1,
          "description": "-1 to 1; 0 removes the route."
        }
      },
      "required": [
        "strip",
        "id",
        "target",
        "amount"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "kinds_list",
    "method": "kinds.list",
    "description": "List the track kinds: bundled ones (audio, midi, signal, trigger), packages from the kinds folder and ones registered by extensions.\n\nA kind says what a track holds and how it is edited; it is not the place for a sound (see kinds.register). Turned-off kinds are listed with enabled false.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "kinds_get",
    "method": "kinds.get",
    "description": "One track kind.\n\nCan fail with: 1001 Not found.\n\nExample (The audio kind): {\"kind\":\"audio\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "kind": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The kind's id."
        }
      },
      "required": [
        "kind"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "kinds_register",
    "method": "kinds.register",
    "description": "Offer a track kind, or replace one with the same id while this connection is open.\n\nOnly for a new sort of content or a new way to edit it (a motor axis, a lighting fixture, clips with their own editor). A kind that holds what a bundled kind holds and opens the same editor is refused with error 1004 and a message saying what it is instead: a sound that shapes audio is an audio effect, a sound played by notes is an instrument and something that changes notes is a MIDI effect; each is a Faust or WebAssembly module that loads on any track (slots.set, midifx.add). docs/EXTENDING.md has the whole decision guide. Goes away when this connection closes; tracks already made from it stay, with everything they hold. A kind with an id that is taken (even audio or midi) covers it until then. Slot files must be absolute paths and follow slots.set's rules; a kind folder (~/.signalbox/kinds) is the way to ship files with a kind.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1007 Only from this computer; 1010 Show-safe mode is on.\n\nExample (Offer a motor axis track): {\"kind\":{\"id\":\"org.example.axis\",\"name\":\"Motor axis\",\"holds\":[\"signal\"],\"signal\":{\"type\":\"\",\"port\":\"\",\"loop\":0,\"lanes\":[{\"id\":\"position\",\"name\":\"Position\",\"max\":1,\"address\":\"/axis/position\"}]},\"colour\":\"#0d9488\"}}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "kind": {
          "type": "object",
          "required": [
            "id"
          ],
          "properties": {
            "id": {
              "type": "string",
              "minLength": 1,
              "maxLength": 200,
              "description": "A track kind's id (letters, digits and . - _ /). Bundled: audio (records and plays audio), midi (notes into an instrument) and signal (curve and cue lanes for an output port such as lights). Kind packages and extensions add more."
            },
            "name": {
              "type": "string",
              "maxLength": 200,
              "description": "Display name, also the base of new tracks' names (\"Motor axis 1\")."
            },
            "description": {
              "type": "string",
              "description": "One sentence for menus."
            },
            "holds": {
              "type": "array",
              "items": {
                "type": "string",
                "enum": [
                  "audio",
                  "midi",
                  "signal"
                ]
              },
              "description": "What its tracks hold: audio and midi clips, or signal lanes (not both)."
            },
            "inputs": {
              "type": "object",
              "additionalProperties": false,
              "properties": {
                "audio": {
                  "type": "boolean",
                  "description": "New tracks listen to the first audio input."
                },
                "midi": {
                  "type": "boolean",
                  "description": "New tracks take notes from every MIDI input."
                }
              }
            },
            "monitor": {
              "type": "string",
              "enum": [
                "off",
                "auto",
                "on"
              ],
              "description": "When a track's input is heard: never, while armed, or always."
            },
            "gain": {
              "type": "number",
              "minimum": 0,
              "maximum": 4,
              "description": "Starting fader, linear (default 0.8)."
            },
            "player": {
              "type": "string",
              "enum": [
                "stretch",
                "varispeed"
              ],
              "description": "How a track plays audio clips that follow the tempo. stretch keeps their pitch while the tempo moves (the time stretcher). varispeed plays them faster or slower like tape, so pitch follows speed; on a varispeed track new audio clips follow the tempo from the start. Clips at their own speed play the same either way."
            },
            "slots": {
              "type": "array",
              "items": {
                "type": "object",
                "additionalProperties": false,
                "required": [
                  "slot",
                  "kind"
                ],
                "properties": {
                  "slot": {
                    "type": "integer",
                    "minimum": 0,
                    "maximum": 127,
                    "description": "0 the instrument slot, 1 and up the inserts."
                  },
                  "kind": {
                    "type": "string",
                    "description": "builtin, faust, wasm or plugin, as slots.set."
                  },
                  "name": {
                    "type": "string"
                  },
                  "path": {
                    "type": "string",
                    "description": "A file; relative paths are inside the kind's folder."
                  },
                  "code": {
                    "type": "string"
                  },
                  "pluginId": {
                    "type": "string"
                  }
                }
              },
              "description": "What new tracks start with in their slots. Starting slots alone do not make a kind: the instrument or effect itself is a module."
            },
            "signal": {
              "description": "For kinds that hold signal: the lanes, port and loop new tracks start with.",
              "oneOf": [
                {
                  "type": "object",
                  "additionalProperties": false,
                  "required": [
                    "type",
                    "port",
                    "loop",
                    "lanes"
                  ],
                  "properties": {
                    "type": {
                      "type": "string",
                      "description": "The track type it was made from; \"\" for a plain signal track."
                    },
                    "port": {
                      "type": "string",
                      "description": "Output port id; \"\" for none."
                    },
                    "loop": {
                      "type": "number",
                      "minimum": 0,
                      "description": "Lanes repeat every this many quarters; 0 plays once."
                    },
                    "lanes": {
                      "type": "array",
                      "items": {
                        "type": "object",
                        "additionalProperties": false,
                        "required": [
                          "id"
                        ],
                        "description": "One lane of a signal track: a curve (a value over time) or cues (moments). The core does not interpret address; the port does.",
                        "properties": {
                          "id": {
                            "type": "string",
                            "minLength": 1,
                            "maxLength": 100
                          },
                          "name": {
                            "type": "string",
                            "maxLength": 200
                          },
                          "kind": {
                            "type": "string",
                            "enum": [
                              "curve",
                              "cues"
                            ]
                          },
                          "min": {
                            "type": "number"
                          },
                          "max": {
                            "type": "number"
                          },
                          "default": {
                            "type": "number"
                          },
                          "address": {
                            "type": "string",
                            "maxLength": 200,
                            "description": "Where the port sends this lane, e.g. \"1/12\" for DMX universe 1, channel 12."
                          },
                          "points": {
                            "type": "array",
                            "items": {
                              "type": "object",
                              "additionalProperties": false,
                              "required": [
                                "quarter",
                                "value"
                              ],
                              "properties": {
                                "quarter": {
                                  "type": "number",
                                  "minimum": 0,
                                  "description": "Position in quarter notes on the track's clock (within the loop, if the track loops)."
                                },
                                "value": {
                                  "type": "number"
                                },
                                "step": {
                                  "type": "boolean",
                                  "description": "Hold this value until the next point instead of ramping to it."
                                }
                              }
                            }
                          },
                          "cues": {
                            "type": "array",
                            "items": {
                              "type": "object",
                              "additionalProperties": false,
                              "required": [
                                "quarter",
                                "name"
                              ],
                              "properties": {
                                "quarter": {
                                  "type": "number",
                                  "minimum": 0
                                },
                                "name": {
                                  "type": "string",
                                  "maxLength": 200
                                },
                                "data": {
                                  "description": "Anything; passed to the port with the cue."
                                }
                              }
                            }
                          },
                          "level": {
                            "type": "boolean",
                            "description": "A level, such as a dimmer: the intensity of the groups the track sits in scales it toward min. Default false."
                          }
                        }
                      }
                    },
                    "controls": {
                      "type": "array",
                      "description": "The track type's mixer controls, kept as declared."
                    }
                  }
                },
                {
                  "type": "null"
                }
              ]
            },
            "editor": {
              "type": "string",
              "description": "What opens on a clip or lane: piano-roll, audio, signal-lanes, none, or panel:<extension id>."
            },
            "lane": {
              "type": "string",
              "description": "How the arrange lane is drawn: notes, waveform, signal or blocks."
            },
            "colour": {
              "type": "string",
              "description": "#rrggbb, or empty for the theme's colour."
            },
            "controls": {
              "type": "array",
              "description": "The mixer strip's controls, as mixer.declareControls takes them; empty for the standard set."
            },
            "midiEffects": {
              "description": "Whether its tracks have a MIDI-effect chain (true or false), or the MIDI effects new tracks start with, in order (which also turns the chain on). Defaults to on for kinds that hold MIDI.",
              "oneOf": [
                {
                  "type": "boolean"
                },
                {
                  "type": "array",
                  "items": {
                    "type": "object",
                    "additionalProperties": false,
                    "required": [
                      "kind"
                    ],
                    "properties": {
                      "kind": {
                        "type": "string",
                        "description": "builtin, wasm or plugin, as midifx.add."
                      },
                      "name": {
                        "type": "string"
                      },
                      "path": {
                        "type": "string",
                        "description": "A file; relative paths are inside the kind's folder."
                      },
                      "code": {
                        "type": "string"
                      },
                      "pluginId": {
                        "type": "string"
                      }
                    }
                  }
                }
              ]
            }
          },
          "description": "The kind, as in a package's signalbox-kind.json."
        }
      },
      "required": [
        "kind"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "kinds_unregister",
    "method": "kinds.unregister",
    "description": "Take back a track kind this connection registered.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Take back the motor axis kind): {\"kind\":\"org.example.axis\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "kind": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The kind's id."
        }
      },
      "required": [
        "kind"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "kinds_setEnabled",
    "method": "kinds.setEnabled",
    "description": "Turn a track kind on or off, and remember the choice.\n\nA kind that is off is not offered by Add track or tracks.add. Tracks that already use it keep working. Bundled kinds can be turned off too.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Turn off signal tracks): {\"kind\":\"signal\",\"enabled\":false}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "kind": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The kind's id."
        },
        "enabled": {
          "type": "boolean",
          "description": "True to offer it."
        }
      },
      "required": [
        "kind",
        "enabled"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "kinds_reload",
    "method": "kinds.reload",
    "description": "Read the kinds folder again (~/.signalbox/kinds), after adding, changing or removing a package.\n\nPackages that could not be read, and packages that are not a track kind at all (a bundled kind with an effect or instrument loaded), are listed in errors with what to do instead.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\n\nCan fail with: 1007 Only from this computer.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "library_list",
    "method": "library.list",
    "description": "List everything installed on this computer: extensions, track kinds, signal track types, sound modules, themes and layouts.\n\nOne list for Settings > Extensions, with what each item adds, where it came from, whether it is on and what can be done with it. Extensions come first, then the rest; things an extension registered (track types, outputs, themes) appear both under the extension's adds and as items of their own with from set.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\n\nCan fail with: 1007 Only from this computer.\n\nExample (The track kinds): {\"type\":\"kind\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "type": {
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
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "library_setEnabled",
    "method": "library.setEnabled",
    "description": "Turn an extension, track kind or sound module on or off, and remember the choice.\n\nExtensions start or stop; kinds and modules stop being offered in menus. Tracks and slots that already use them keep working. Things an extension registered go with the extension: turn the extension off instead. Turning an extension on or off, or restarting it, sends extensions.changed instead.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on; 1007 Only from this computer.\n\nExample (Turn off the signal track kind): {\"item\":\"kind:signal\",\"enabled\":false}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "item": {
          "type": "string",
          "description": "The item's id from library.list.",
          "minLength": 3
        },
        "enabled": {
          "type": "boolean",
          "description": "True to turn it on."
        }
      },
      "required": [
        "item",
        "enabled"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "library_reload",
    "method": "library.reload",
    "description": "Read an item's files again: restart an extension, or read the kinds folder again.\n\nWithout item, reads the user's folders again (track kinds; themes, layouts and modules are read again on every look anyway). Turning an extension on or off, or restarting it, sends extensions.changed instead.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1007 Only from this computer.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "item": {
          "type": "string",
          "description": "The item's id from library.list; leave out for every folder.",
          "minLength": 3
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "library_remove",
    "method": "library.remove",
    "description": "Remove something installed: forget an extension, or move a theme, layout, kind package or module out of the user's folders.\n\nExtensions are stopped and forgotten; their folder stays. Kind packages and module files move to ~/.signalbox/removed (movedTo says where), so they can be put back. Built-in items and things an extension registered can't be removed; turn them or the extension off instead.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on; 1007 Only from this computer.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "item": {
          "type": "string",
          "description": "The item's id from library.list.",
          "minLength": 3
        }
      },
      "required": [
        "item"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "performance_get",
    "method": "performance.get",
    "description": "Read the CPU load, late audio callbacks and dropouts, overall and per track.\n\nFind what is heavy before it clicks: each track's share of the audio callback, the worst moment since the last reset, and how many callbacks ran late. Poll it once or twice a second for a meter, or wait for performance.dropout.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "performance_reset",
    "method": "performance.reset",
    "description": "Start the peaks and the late and dropout counts again.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_roots",
    "method": "samples.roots",
    "description": "List the library folders and how the scan is going.\n\nLibrary folders are the user's sample folders; everything under them is indexed in the background.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_addRoot",
    "method": "samples.addRoot",
    "description": "Add a sample folder to the library and scan it.\n\nScanning runs in the background (samples.changed reports progress). A folder inside one already in the library is refused; a parent of folders in the library takes their place.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\n\nCan fail with: 1004 Invalid value; 1007 Only from this computer.\n\nExample (Add a folder): {\"path\":\"{repo}/tests/references\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "path": {
          "type": "string",
          "minLength": 1,
          "description": "The folder."
        }
      },
      "required": [
        "path"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_removeRoot",
    "method": "samples.removeRoot",
    "description": "Take a folder out of the library.\n\nIts samples leave the index; tags and favorites are kept and come back if the folder is added again. No files are touched.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\n\nCan fail with: 1001 Not found; 1007 Only from this computer.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "path": {
          "type": "string",
          "minLength": 1,
          "description": "The folder, as samples.roots lists it."
        }
      },
      "required": [
        "path"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_scan",
    "method": "samples.scan",
    "description": "Look for new, changed and deleted files in the library folders.\n\nReturns at once; only new or changed files are analysed again.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "path": {
          "type": "string",
          "description": "One library folder; left out, all of them."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_sources",
    "method": "samples.sources",
    "description": "Folders where sample apps keep their downloads, found on this computer or not.\n\nToday this knows where Splice puts sounds (its desktop app and plugin, and its Ableton Live integration). Add one with samples.addRoot: files are indexed where they are, and each pack shows up as a collection.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_addRemote",
    "method": "samples.addRemote",
    "description": "List samples that are kept somewhere else and not on this computer yet.\n\nFor extensions that mirror the library to a store (see extensions/library-sync). Each sample is listed and searched like any other, marked away, until samples.fetch brings its file to path. Paths that already have a file, or are in the library from a scan, are left alone. Called by an extension, the samples belong to it; otherwise to provider.\n\nCan fail with: 1004 Invalid value.\n\nExample (One kick that is still in the store): {\"samples\":[{\"path\":\"{tmp}/cloud/kick.wav\",\"bytes\":88244,\"seconds\":0.5,\"sampleRate\":44100,\"channels\":2,\"type\":\"one-shot\",\"category\":\"kick\"}],\"provider\":\"org.example.store\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "samples": {
          "type": "array",
          "maxItems": 2000,
          "items": {
            "type": "object",
            "additionalProperties": false,
            "required": [
              "path"
            ],
            "description": "A sample kept somewhere else, with what is known about it, so it can be listed and searched before its file is on this computer.",
            "properties": {
              "path": {
                "type": "string",
                "minLength": 1,
                "maxLength": 4096,
                "description": "A sample file's absolute path on the computer running Signalbox."
              },
              "bytes": {
                "type": "integer",
                "minimum": 0
              },
              "seconds": {
                "type": "number",
                "minimum": 0
              },
              "sampleRate": {
                "type": "number",
                "minimum": 0
              },
              "channels": {
                "type": "integer",
                "minimum": 0
              },
              "bpm": {
                "type": [
                  "number",
                  "null"
                ],
                "minimum": 0
              },
              "key": {
                "type": [
                  "string",
                  "null"
                ]
              },
              "type": {
                "type": "string",
                "enum": [
                  "loop",
                  "one-shot"
                ],
                "description": "A loop repeats in time with a tempo; a one-shot is a single sound (a hit, a note, an effect)."
              },
              "category": {
                "type": "string"
              },
              "peak": {
                "type": "number",
                "minimum": 0
              },
              "loudness": {
                "type": "number",
                "minimum": 0
              },
              "overview": {
                "type": "array",
                "maxItems": 96,
                "items": {
                  "type": "integer",
                  "minimum": 0,
                  "maximum": 255
                },
                "description": "The waveform, as samples.get returns it."
              }
            }
          },
          "description": "Up to 2000 per call."
        },
        "provider": {
          "type": "string",
          "maxLength": 200,
          "description": "Who fetches them, when the caller is not an extension."
        }
      },
      "required": [
        "samples"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_removeRemote",
    "method": "samples.removeRemote",
    "description": "Forget away samples.\n\nOnly samples that are still away, and only the caller's own (an extension's, or provider's). Files that have arrived stay.\n\nExample (Forget everything from one store): {\"provider\":\"org.example.store\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "paths": {
          "type": "array",
          "maxItems": 2000,
          "items": {
            "type": "string",
            "minLength": 1,
            "maxLength": 4096,
            "description": "A sample file's absolute path on the computer running Signalbox."
          },
          "description": "Which; left out, all of them."
        },
        "provider": {
          "type": "string",
          "maxLength": 200,
          "description": "Whose, when the caller is not an extension."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_fetch",
    "method": "samples.fetch",
    "description": "Ask for an away sample's file.\n\nReturns at once. Whoever listed the sample hears samples.fetchRequested, downloads the file to its path and calls samples.arrived; samples.changed follows and the sample is no longer away.\n\nCan fail with: 1001 Not found.\n\nExample (Fetch the kick): {\"path\":\"{tmp}/cloud/kick.wav\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "path": {
          "type": "string",
          "minLength": 1,
          "maxLength": 4096,
          "description": "An away sample."
        }
      },
      "required": [
        "path"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_arrived",
    "method": "samples.arrived",
    "description": "Say that a file is now at its path (or could not be fetched).\n\nThe file is analysed at once and becomes an ordinary sample; a preview that was waiting for it starts. With error, the sample stays away and shows the reason. Also takes in any new sample file without waiting for a scan.\n\nCan fail with: 1001 Not found; 1007 Only from this computer.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "path": {
          "type": "string",
          "minLength": 1,
          "maxLength": 4096,
          "description": "The file."
        },
        "error": {
          "type": "string",
          "maxLength": 500,
          "description": "Why the fetch failed, in words for a person."
        }
      },
      "required": [
        "path"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_search",
    "method": "samples.search",
    "description": "Find samples by words, type, tempo, key, tags and more.\n\nEvery word must appear in the name, folders, category, tags, collections or key; a word starting with - must not. With a tempo range, samples without a tempo are left out.\n\nCan fail with: 1004 Invalid value.\n\nExample (An empty library): {\"text\":\"kick\",\"type\":\"one-shot\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "text": {
          "type": "string",
          "maxLength": 500,
          "description": "Words to look for."
        },
        "type": {
          "type": "string",
          "enum": [
            "loop",
            "one-shot",
            ""
          ],
          "description": "Only loops or only one-shots."
        },
        "category": {
          "type": "string",
          "description": "Only this category (see Sample.category)."
        },
        "bpmMin": {
          "type": "number",
          "minimum": 0,
          "description": "Slowest tempo."
        },
        "bpmMax": {
          "type": "number",
          "minimum": 0,
          "description": "Fastest tempo."
        },
        "key": {
          "type": "string",
          "maxLength": 20,
          "description": "Only this key (C, F#m, Bb minor ...)."
        },
        "keyRelative": {
          "type": "boolean",
          "description": "Also the relative major or minor (Am with C)."
        },
        "favorites": {
          "type": "boolean",
          "description": "Only favorites."
        },
        "tag": {
          "type": "string",
          "description": "Only samples with this tag."
        },
        "collection": {
          "type": "string",
          "description": "Only samples in this collection."
        },
        "root": {
          "type": "string",
          "description": "Only under this library folder."
        },
        "where": {
          "type": "string",
          "enum": [
            "here",
            "away"
          ],
          "description": "here: only files on this computer; away: only samples not downloaded yet. Left out, both."
        },
        "maxSeconds": {
          "type": "number",
          "minimum": 0,
          "description": "Only samples this short or shorter."
        },
        "sort": {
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
        "offset": {
          "type": "integer",
          "minimum": 0,
          "description": "Skip this many (paging)."
        },
        "limit": {
          "type": "integer",
          "minimum": 1,
          "maximum": 1000,
          "description": "At most this many (default 100)."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_get",
    "method": "samples.get",
    "description": "One sample's details.\n\nCan fail with: 1001 Not found.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "path": {
          "type": "string",
          "minLength": 1,
          "maxLength": 4096,
          "description": "The file."
        }
      },
      "required": [
        "path"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_update",
    "method": "samples.update",
    "description": "Favorite, tag or file a sample, or correct its tempo, key, type or category.\n\nOnly the fields given change. tags and collections replace the lists. null puts tempo, key, type or category back to what analysis found. A file outside the library can be tagged from this computer too; it is analysed on the spot.\n\nCan fail with: 1001 Not found; 1007 Only from this computer.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "path": {
          "type": "string",
          "minLength": 1,
          "maxLength": 4096,
          "description": "The file."
        },
        "favorite": {
          "type": "boolean",
          "description": "Star it."
        },
        "tags": {
          "type": "array",
          "maxItems": 100,
          "items": {
            "type": "string",
            "maxLength": 100
          },
          "description": "Its tags, all of them."
        },
        "collections": {
          "type": "array",
          "maxItems": 100,
          "items": {
            "type": "string",
            "maxLength": 100
          },
          "description": "The collections it is in, all of them."
        },
        "bpm": {
          "type": [
            "number",
            "null"
          ],
          "minimum": 0,
          "maximum": 999,
          "description": "Its tempo; 0 for none; null: back to the detected one."
        },
        "key": {
          "type": [
            "string",
            "null"
          ],
          "maxLength": 20,
          "description": "Its key; empty for none; null: back to the detected one."
        },
        "type": {
          "oneOf": [
            {
              "type": "string",
              "enum": [
                "loop",
                "one-shot"
              ],
              "description": "A loop repeats in time with a tempo; a one-shot is a single sound (a hit, a note, an effect)."
            },
            {
              "type": "null"
            }
          ],
          "description": "Loop or one-shot; null: back to the detected one."
        },
        "category": {
          "type": [
            "string",
            "null"
          ],
          "maxLength": 50,
          "description": "Its category; null: back to the detected one."
        }
      },
      "required": [
        "path"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_facets",
    "method": "samples.facets",
    "description": "What the library holds: counts by category, key, tag and collection.\n\nUseful for filter menus.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_renameCollection",
    "method": "samples.renameCollection",
    "description": "Rename a collection, or remove it (empty name) from every sample.\n\nExample (No such collection): {\"from\":\"Old\",\"to\":\"New\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "from": {
          "type": "string",
          "minLength": 1,
          "description": "The collection."
        },
        "to": {
          "type": "string",
          "description": "Its new name; empty removes it."
        }
      },
      "required": [
        "from",
        "to"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_preview",
    "method": "samples.preview",
    "description": "Audition a sample on the main outputs, transport running or not.\n\nStarting another sample replaces the one playing. With sync, a sample with a tempo is stretched to the project tempo (pitch kept) and, when the transport runs, starts in time with the beat. An away sample is fetched first (fetching is true in the reply) and plays when it arrives.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1007 Only from this computer.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "path": {
          "type": "string",
          "minLength": 1,
          "maxLength": 4096,
          "description": "Any audio file on this computer."
        },
        "sync": {
          "type": "boolean",
          "description": "Follow the project tempo."
        },
        "loop": {
          "type": "boolean",
          "description": "Repeat until stopped."
        },
        "gain": {
          "type": "number",
          "minimum": 0,
          "maximum": 2,
          "description": "Level, default 0.7."
        },
        "start": {
          "type": "number",
          "minimum": 0,
          "description": "Start this many seconds in."
        }
      },
      "required": [
        "path"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_stopPreview",
    "method": "samples.stopPreview",
    "description": "Stop auditioning.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_previewState",
    "method": "samples.previewState",
    "description": "What is being auditioned, and where it is.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_missing",
    "method": "samples.missing",
    "description": "Audio files the open project uses that can't be found, with library files of the same name.\n\nClips whose file is missing play silence until relinked; saving keeps the path they expect.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_relink",
    "method": "samples.relink",
    "description": "Point every clip that uses a missing (or any) file at another WAV file.\n\nEach clip keeps where it starts and which part of the source it plays. Undoable.\n\nOnly works for programs on the same computer as Signalbox (this MCP server normally is).\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1004 Invalid value; 1007 Only from this computer; 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "from": {
          "type": "string",
          "minLength": 1,
          "description": "The file the clips use now."
        },
        "to": {
          "type": "string",
          "minLength": 1,
          "description": "The WAV file to use instead."
        }
      },
      "required": [
        "from",
        "to"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "samples_relinkFound",
    "method": "samples.relinkFound",
    "description": "Relink every missing file that the library has a likely match for.\n\nA match is a library file with the same name (the same size wins). Undoable, one step per file. Each relinked track sends track.changed.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_setMidiOutput",
    "method": "tracks.setMidiOutput",
    "description": "Send a track's MIDI to an external synth or another program.\n\nThe track's notes and controllers (from its clips and the live input it monitors) go to the named MIDI output as well as to its instrument, sample-accurate within each audio block. Empty its instrument slot to hear only the external synth. A note-off goes out only for a note that was sent, and changing or clearing the output ends notes left sounding on the old one. The host opens the output by name; when no output has that name nothing is sent. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Play the bells on an external synth, channel 2): {\"track\":\"bells\",\"device\":\"IAC Driver Bus 1\",\"channel\":2}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "device": {
          "type": [
            "string",
            "null"
          ],
          "description": "The MIDI output's name, or null to stop sending."
        },
        "channel": {
          "type": "integer",
          "minimum": 0,
          "maximum": 16,
          "description": "1-16 to put everything on one channel; 0 (the default) keeps each message's own."
        }
      },
      "required": [
        "track",
        "device"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "tracks_playNote",
    "method": "tracks.playNote",
    "description": "Play a note into a track now, as a keyboard would: for screen keyboards, phones, panels and agents.\n\nThe note goes to the track's MIDI effects and instrument at once, whether or not the track is armed. Velocity 0 releases it, so send one call to press and one to let go. While the transport is recording on an armed track the note goes into the take; otherwise it is remembered and clips.capture can make a clip of it afterwards. For pads of a drum rack by pad number, see drums.hit.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Press middle C): {\"track\":\"bells\",\"note\":60,\"velocity\":0.9}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "note": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "MIDI note number; 60 is middle C."
        },
        "velocity": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "description": "How hard, 0 to 1. 0 releases the note. Default 0.8."
        },
        "channel": {
          "type": "integer",
          "minimum": 1,
          "maximum": 16,
          "description": "MIDI channel, 1 to 16. Default 1."
        }
      },
      "required": [
        "track",
        "note"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "racks_get",
    "method": "racks.get",
    "description": "Read the rack in a slot: its chains, devices, zones and macros.\n\nLoad a new rack with slots.set kind \"rack\" (name \"audio\" or \"instrument\"), or wrap what a slot holds with racks.group. Its knobs are ordinary parameters of the slot: see mixer.parameters.\n\nCan fail with: 1001 Not found.\n\nExample (Read a new audio rack): {\"strip\":\"drums\",\"slot\":1}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track or group."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot that holds the rack."
        }
      },
      "required": [
        "strip",
        "slot"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "racks_set",
    "method": "racks.set",
    "description": "Change a rack: add or remove chains and devices, set zones, map macros, add modulators.\n\nSend the whole rack back with your changes. Devices whose id and source stay the same keep running (with their sound and settings); new ones load now, removed ones stop. Give new chains, devices and modulators new ids (c, d and m followed by a number, see nextId). A macro moves each mapped device parameter from min (macro at 0) to max (macro at 1). One undo step. Modulators move macros by themselves; their settings are parameters (see Rack).\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1003 Capability unavailable; 1007 Only from this computer; 1010 Show-safe mode is on.\n\nExample (A dry chain and a wet chain picked by the chain selector): {\"strip\":\"drums\",\"slot\":1,\"rack\":{\"type\":\"audio\",\"chains\":[{\"id\":\"c1\",\"name\":\"Dry\",\"devices\":[]},{\"id\":\"c2\",\"name\":\"Wet\",\"select\":[64,127],\"devices\":[]}],\"macros\":[{\"name\":\"Space\"}]}}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track or group."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot that holds the rack."
        },
        "rack": {
          "type": "object",
          "description": "The rack as racks.get gives it (errors and now are ignored).",
          "required": [
            "type",
            "chains",
            "macros"
          ],
          "properties": {
            "type": {
              "type": "string",
              "enum": [
                "audio",
                "instrument"
              ]
            },
            "nextId": {
              "type": "integer",
              "minimum": 1,
              "description": "Next free number for new chain (c), device (d) and modulator (m) ids."
            },
            "chains": {
              "type": "array",
              "maxItems": 32,
              "items": {
                "type": "object",
                "required": [
                  "id"
                ],
                "properties": {
                  "id": {
                    "type": "string",
                    "description": "Like c1. Stays the same for the chain's life."
                  },
                  "name": {
                    "type": "string",
                    "maxLength": 200
                  },
                  "keys": {
                    "type": "array",
                    "items": {
                      "type": "integer",
                      "minimum": 0,
                      "maximum": 127
                    },
                    "minItems": 2,
                    "maxItems": 2,
                    "description": "Lowest and highest note this chain plays (instrument racks). Default [0, 127]."
                  },
                  "velocities": {
                    "type": "array",
                    "items": {
                      "type": "integer",
                      "minimum": 1,
                      "maximum": 127
                    },
                    "minItems": 2,
                    "maxItems": 2,
                    "description": "Velocities this chain plays (instrument racks). Default [1, 127]."
                  },
                  "select": {
                    "type": "array",
                    "items": {
                      "type": "integer",
                      "minimum": 0,
                      "maximum": 127
                    },
                    "minItems": 2,
                    "maxItems": 2,
                    "description": "Chain selector values that turn this chain on. Default [0, 127]."
                  },
                  "devices": {
                    "type": "array",
                    "maxItems": 64,
                    "items": {
                      "type": "object",
                      "required": [
                        "id",
                        "spec"
                      ],
                      "properties": {
                        "id": {
                          "type": "string",
                          "description": "Like d2. Stays the same for the device's life; devices keep running while ids stay."
                        },
                        "spec": {
                          "type": "object",
                          "description": "What to load, as for slots.set: kind (builtin, faust, wasm, plugin), name, code, path, pluginId, sandbox, state.",
                          "required": [
                            "kind"
                          ],
                          "properties": {
                            "kind": {
                              "type": "string"
                            }
                          }
                        }
                      }
                    }
                  }
                }
              }
            },
            "macros": {
              "type": "array",
              "minItems": 1,
              "maxItems": 16,
              "items": {
                "type": "object",
                "properties": {
                  "name": {
                    "type": "string",
                    "maxLength": 200
                  },
                  "maps": {
                    "type": "array",
                    "items": {
                      "type": "object",
                      "required": [
                        "device",
                        "param"
                      ],
                      "properties": {
                        "device": {
                          "type": "string"
                        },
                        "param": {
                          "type": "string"
                        },
                        "min": {
                          "type": "number",
                          "description": "The parameter's value at macro 0."
                        },
                        "max": {
                          "type": "number",
                          "description": "The parameter's value at macro 1."
                        }
                      }
                    }
                  }
                }
              }
            },
            "modulators": {
              "type": "array",
              "maxItems": 16,
              "description": "Modulators that move macros by themselves. Each adds its output times amount to the macros it targets. Their settings are parameters <id>.<setting> (all: on, depth; lfo: shape, sync, rate, division, phase; random: sync, rate, division, smooth; steps: division, glide, s1..sN; envelope: attack, decay, sustain, release in ms; follower: attack, release, gain; signal: value, smooth). A signal modulator's value is a plain 0..1 input, so automation, signal lanes, MIDI learn, OSC and extensions can all drive macros through it.",
              "items": {
                "type": "object",
                "required": [
                  "id",
                  "type"
                ],
                "properties": {
                  "id": {
                    "type": "string",
                    "description": "Like m1. Stays the same for the modulator's life."
                  },
                  "type": {
                    "type": "string",
                    "enum": [
                      "lfo",
                      "random",
                      "steps",
                      "envelope",
                      "follower",
                      "signal"
                    ],
                    "description": "lfo: a wave, free in Hz or locked to the track's own clock. random: sample and hold, smoothable. steps: a step sequencer on the clock. envelope: opens on the notes the rack hears. follower: follows the audio level. signal: a 0..1 input anything can set."
                  },
                  "name": {
                    "type": "string",
                    "maxLength": 200
                  },
                  "steps": {
                    "type": "integer",
                    "minimum": 1,
                    "maximum": 32,
                    "description": "Steps: how many (default 8)."
                  },
                  "targets": {
                    "type": "array",
                    "items": {
                      "type": "object",
                      "required": [
                        "macro"
                      ],
                      "properties": {
                        "macro": {
                          "type": "integer",
                          "minimum": 1,
                          "maximum": 16,
                          "description": "Which macro, 1 for macro1."
                        },
                        "amount": {
                          "type": "number",
                          "minimum": -1,
                          "maximum": 1,
                          "description": "How far it moves the macro: output times amount (default 0.5)."
                        }
                      }
                    }
                  }
                }
              }
            },
            "errors": {
              "type": "object",
              "additionalProperties": {
                "type": "string"
              },
              "description": "Devices that failed to load, by id, with why. Read only."
            },
            "now": {
              "type": "object",
              "description": "Read only: where each macro is now with its modulation (0..1), and each modulator's output (lfo and random -1..1, the others 0..1).",
              "properties": {
                "macros": {
                  "type": "array",
                  "items": {
                    "type": "number"
                  }
                },
                "modulators": {
                  "type": "array",
                  "items": {
                    "type": "number"
                  }
                }
              }
            }
          }
        }
      },
      "required": [
        "strip",
        "slot",
        "rack"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "racks_group",
    "method": "racks.group",
    "description": "Put what a slot holds into a new rack, as its first chain.\n\nThe device keeps its settings, parameter values, automation and controls (their targets move from param:SLOT:ID to param:SLOT:dN.ID). An instrument slot becomes an instrument rack, an effect an audio rack. One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Wrap the synth in an instrument rack): {\"strip\":\"drums\",\"slot\":0}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track or group."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot that holds the rack."
        }
      },
      "required": [
        "strip",
        "slot"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "racks_presets",
    "method": "racks.presets",
    "description": "List the rack presets that come with Signalbox.\n\nReady-made racks with their macros named and mapped: audio effect racks Space (an echo into a reverb), Glue (a compressor and an EQ for a group or the mix), Crunch (an amp into a bit crusher), Low end (a compressor into a bass enhancer for a bass part), Room (a short reverb for a piano or a guitar) and Wide beside dry (the sound as it is beside a chorused copy), and instrument racks Piano and strings (two layers), Bass under keys (an upright bass below middle C, an electric piano above) and Choir and bells (two layers). Each has its `name`, a `description` of what the macros do, its `type` and the whole `rack`. To load one, make a rack with `slots.set` (kind `rack`, name `audio` or `instrument` to match the `type`) and send the preset's `rack` to `racks.set`; the macros are then the slot's parameters `macro1`, `macro2` and so on (`mixer.parameters`). In the app they are at the top of the rack presets in the slot menus, above the ones saved with Save rack as preset. A preset whose devices are not installed is left out of the list.\n\nExample (The audio racks): {\"type\":\"audio\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "type": {
          "type": "string",
          "enum": [
            "audio",
            "instrument"
          ],
          "description": "Only presets of this type. Default: both."
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "midifx_list",
    "method": "midifx.list",
    "description": "The MIDI effects on a track, in the order notes meet them.\n\nMIDI effects sit in front of the instrument and change notes as they pass: clip notes, live playing and the track's pattern alike. What comes out of the last one is what the instrument, the inserts and the track's MIDI output get. Recordings keep what was played in, before the effects.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (The bells start with none): {\"track\":\"bells\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "midifx_add",
    "method": "midifx.add",
    "description": "Add a MIDI effect to a track: an arpeggiator, a chord, a scale, a Wasm MIDI effect or a plugin's MIDI effect.\n\nBuilt-ins load at once; modules and plugins load in the background (loading is true until they are ready; track.changed says when). Something that is not a MIDI effect stays in its place with an error and passes notes through. Use midifx.catalog for what is installed.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1007 Only from this computer; 1003 Capability unavailable; 1010 Show-safe mode is on.\n\nExample (Arpeggiate the bells): {\"track\":\"bells\",\"kind\":\"builtin\",\"name\":\"arpeggiator\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "index": {
          "type": "integer",
          "minimum": 0,
          "maximum": 63,
          "description": "Where in the chain, from 0; leave it out to add at the end."
        },
        "kind": {
          "type": "string",
          "enum": [
            "builtin",
            "wasm",
            "plugin"
          ],
          "description": "What to load: \"builtin\" (arpeggiator, chord, scale or note-length), \"wasm\" (a WebAssembly module whose meta says \"midiEffect\": true, see docs/WASM.md) or \"plugin\" (an AU MIDI FX or a VST3 that plays MIDI, desktop app only)."
        },
        "name": {
          "type": "string",
          "maxLength": 200,
          "description": "Built-in effect name, or a display name for a WebAssembly module."
        },
        "code": {
          "type": "string",
          "maxLength": 1000000,
          "description": "The module's bytes in base64, for kind wasm."
        },
        "path": {
          "type": "string",
          "maxLength": 4096,
          "description": "A .wasm file on this computer. Reloaded when the file changes. Only from programs on this computer."
        },
        "pluginId": {
          "type": "string",
          "maxLength": 1000,
          "description": "The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded."
        },
        "sandbox": {
          "type": "boolean",
          "default": false,
          "description": "For plugins: run it in its own process (see slots.set)."
        }
      },
      "required": [
        "track",
        "kind"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "midifx_set",
    "method": "midifx.set",
    "description": "Replace the MIDI effect in one place of a track's chain.\n\nKeeps its place and bypass; parameter values start again from the new effect's defaults.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1007 Only from this computer; 1003 Capability unavailable; 1010 Show-safe mode is on.\n\nExample (Swap the arpeggiator for a chord): {\"track\":\"bells\",\"index\":0,\"kind\":\"builtin\",\"name\":\"chord\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "index": {
          "type": "integer",
          "minimum": 0,
          "maximum": 63,
          "description": "The effect's place in the chain, from 0."
        },
        "kind": {
          "type": "string",
          "enum": [
            "builtin",
            "wasm",
            "plugin"
          ],
          "description": "What to load: \"builtin\" (arpeggiator, chord, scale or note-length), \"wasm\" (a WebAssembly module whose meta says \"midiEffect\": true, see docs/WASM.md) or \"plugin\" (an AU MIDI FX or a VST3 that plays MIDI, desktop app only)."
        },
        "name": {
          "type": "string",
          "maxLength": 200,
          "description": "Built-in effect name, or a display name for a WebAssembly module."
        },
        "code": {
          "type": "string",
          "maxLength": 1000000,
          "description": "The module's bytes in base64, for kind wasm."
        },
        "path": {
          "type": "string",
          "maxLength": 4096,
          "description": "A .wasm file on this computer. Reloaded when the file changes. Only from programs on this computer."
        },
        "pluginId": {
          "type": "string",
          "maxLength": 1000,
          "description": "The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded."
        },
        "sandbox": {
          "type": "boolean",
          "default": false,
          "description": "For plugins: run it in its own process (see slots.set)."
        }
      },
      "required": [
        "track",
        "index",
        "kind"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "midifx_remove",
    "method": "midifx.remove",
    "description": "Take a MIDI effect out of a track's chain.\n\nNotes it was playing stop.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Remove the arpeggiator): {\"track\":\"bells\",\"index\":0}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "index": {
          "type": "integer",
          "minimum": 0,
          "maximum": 63,
          "description": "The effect's place in the chain, from 0."
        }
      },
      "required": [
        "track",
        "index"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "midifx_move",
    "method": "midifx.move",
    "description": "Move a MIDI effect to another place in the chain.\n\nThe effects between shift over. Order matters: a scale before an arpeggiator corrects the held notes, after it corrects each step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Put the chord first): {\"track\":\"bells\",\"from\":1,\"to\":0}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "from": {
          "type": "integer",
          "minimum": 0,
          "maximum": 63,
          "description": "Its place now."
        },
        "to": {
          "type": "integer",
          "minimum": 0,
          "maximum": 63,
          "description": "Its new place."
        }
      },
      "required": [
        "track",
        "from",
        "to"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "midifx_setBypass",
    "method": "midifx.setBypass",
    "description": "Turn a MIDI effect off (notes pass through) or back on.\n\nSafe during a show. Notes it was playing stop when it changes.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Bypass the arpeggiator): {\"track\":\"bells\",\"index\":0,\"bypass\":true}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "index": {
          "type": "integer",
          "minimum": 0,
          "maximum": 63,
          "description": "The effect's place in the chain, from 0."
        },
        "bypass": {
          "type": "boolean",
          "description": "True passes notes through untouched."
        }
      },
      "required": [
        "track",
        "index",
        "bypass"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "midifx_setParameter",
    "method": "midifx.setParameter",
    "description": "Set a parameter of a MIDI effect.\n\nThe value is clamped to the parameter's range (list parameters round to a whole number) and kept with the project. Safe during a show.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Arpeggiate in eighths): {\"track\":\"bells\",\"index\":0,\"id\":\"rate\",\"value\":1}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "index": {
          "type": "integer",
          "minimum": 0,
          "maximum": 63,
          "description": "The effect's place in the chain, from 0."
        },
        "id": {
          "type": "string",
          "minLength": 1,
          "maxLength": 200,
          "description": "The parameter's id, from midifx.list."
        },
        "value": {
          "type": "number",
          "description": "The new value, in the parameter's range."
        }
      },
      "required": [
        "track",
        "index",
        "id",
        "value"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "midifx_presets",
    "method": "midifx.presets",
    "description": "List the presets of a MIDI effect.\n\nPresets are named sets of parameter values. A WebAssembly MIDI effect brings its own in a NAME.presets.json file beside it, the built-in effects (arpeggiator, chord, scale, note-length) come with theirs, and people save more with midifx.savePreset. A plugin has none here, and canSave is false for it. Sorted by name; a saved preset hides an effect's own preset of the same name. `current` marks the preset the effect's parameters sit on.\n\nCan fail with: 1001 Not found.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "index": {
          "type": "integer",
          "minimum": 0,
          "maximum": 63,
          "description": "The effect's place in the chain, from 0."
        }
      },
      "required": [
        "track",
        "index"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "midifx_applyPreset",
    "method": "midifx.applyPreset",
    "description": "Set a MIDI effect's parameters to a preset.\n\nEvery parameter the preset names goes to its value and the others go back to how they start, in one undo step. A value for a parameter the effect does not have is skipped; `set` counts the ones that were set.\n\nCan fail with: 1001 Not found.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "index": {
          "type": "integer",
          "minimum": 0,
          "maximum": 63,
          "description": "The effect's place in the chain, from 0."
        },
        "name": {
          "type": "string",
          "minLength": 1,
          "maxLength": 80,
          "description": "The preset's name, from midifx.presets."
        }
      },
      "required": [
        "track",
        "index",
        "name"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "midifx_savePreset",
    "method": "midifx.savePreset",
    "description": "Save a MIDI effect's parameter values as a preset.\n\nWrites the current value of every parameter to a file in the presets folder of this computer (~/.signalbox/presets/midi-effects/EFFECT/NAME.json), where every project finds it. Saving under a name that exists replaces that preset; an effect's own presets are never changed, a saved one of the same name is shown instead. The name is also the file's name, so it cannot hold / \\ : * ? \" < > |. Plugins keep their own presets and cannot be saved here.\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1003 Capability unavailable; 1006 Failed.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "index": {
          "type": "integer",
          "minimum": 0,
          "maximum": 63,
          "description": "The effect's place in the chain, from 0."
        },
        "name": {
          "type": "string",
          "minLength": 1,
          "maxLength": 80,
          "description": "What to call the preset."
        }
      },
      "required": [
        "track",
        "index",
        "name"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "midifx_removePreset",
    "method": "midifx.removePreset",
    "description": "Remove a MIDI effect preset someone saved.\n\nMoves the preset's file to ~/.signalbox/removed, so a slip can be undone by moving it back. Presets that came with an effect stay; if a saved preset was hiding one of those, the effect's own shows again.\n\nCan fail with: 1001 Not found; 1004 Invalid value.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "index": {
          "type": "integer",
          "minimum": 0,
          "maximum": 63,
          "description": "The effect's place in the chain, from 0."
        },
        "name": {
          "type": "string",
          "minLength": 1,
          "maxLength": 80,
          "description": "The preset's name, from midifx.presets."
        }
      },
      "required": [
        "track",
        "index",
        "name"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "midifx_catalog",
    "method": "midifx.catalog",
    "description": "What can go in a MIDI-effect chain on this computer.\n\nThe built-in effects, then the WebAssembly MIDI effects that are turned on in Settings > Extensions (from the modules folders and from extensions such as the MIDI effects pack). Plugins are listed by the desktop app's plugin browser.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_setAutomationMode",
    "method": "mixer.setAutomationMode",
    "description": "Choose how a strip uses its automation: off, read, touch, latch or write.\n\nRecordings in progress on the strip end where they are. Undoable.\n\nCan fail with: 1001 Not found.\n\nExample (Record the bells' fader by touch): {\"strip\":\"bells\",\"mode\":\"touch\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a group id or \"master\"."
        },
        "mode": {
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
      },
      "required": [
        "strip",
        "mode"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_reenableAutomation",
    "method": "mixer.reenableAutomation",
    "description": "Let lanes overridden by hand play again.\n\nOne lane (strip and target), every lane of a strip (strip only) or every lane of every strip (no params).\n\nCan fail with: 1001 Not found.",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a group id or \"master\". Leave out for every strip."
        },
        "target": {
          "type": "string",
          "description": "One lane's target. Leave out for every lane of the strip.",
          "minLength": 1,
          "maxLength": 300
        }
      },
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_touchControl",
    "method": "mixer.touchControl",
    "description": "Hold or let go of a control, for touch and latch recording.\n\nA surface with touch-sensitive faders calls this when a fader is grabbed (down true) and released (false). Without it a control counts as held while it keeps moving and as let go after half a second without a change.\n\nCan fail with: 1001 Not found.\n\nExample (Grab the bells' fader): {\"strip\":\"bells\",\"target\":\"gain\",\"down\":true}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a group id or \"master\"."
        },
        "target": {
          "type": "string",
          "description": "The control's target.",
          "minLength": 1,
          "maxLength": 300
        },
        "down": {
          "type": "boolean",
          "description": "True when grabbed, false when let go."
        }
      },
      "required": [
        "strip",
        "target",
        "down"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_shiftAutomation",
    "method": "mixer.shiftAutomation",
    "description": "Move or copy every lane's points in a range of a strip.\n\nPoints from `from` up to `to` (quarters on the strip's clock) move by `delta` quarters, replacing what was at the destination; with copy true the originals stay. Lanes with no point in the range are left alone. One undo step. clips.move and clips.duplicate do this themselves when automationFollowsClips is on.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Move the bells' automation in the first bar a bar later): {\"strip\":\"bells\",\"from\":0,\"to\":4,\"delta\":4}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "strip": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "A track id, a group id or \"master\"."
        },
        "from": {
          "type": "number",
          "minimum": 0,
          "description": "Start of the range, in quarters."
        },
        "to": {
          "type": "number",
          "minimum": 0,
          "description": "End of the range, in quarters (after from)."
        },
        "delta": {
          "type": "number",
          "description": "Quarters to move by (negative: earlier)."
        },
        "copy": {
          "type": "boolean",
          "description": "True to keep the originals. Default false."
        }
      },
      "required": [
        "strip",
        "from",
        "to",
        "delta"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "mixer_setAutomationFollowsClips",
    "method": "mixer.setAutomationFollowsClips",
    "description": "Choose whether moving or duplicating a clip takes the automation under it along.\n\nSaved with the project. On by default.\n\nRefused while show-safe mode is on (show.set).\n\nExample (Keep automation where it is when clips move): {\"on\":false}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "on": {
          "type": "boolean",
          "description": "True to move automation with clips."
        }
      },
      "required": [
        "on"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "transport_setQuantize",
    "method": "transport.setQuantize",
    "description": "Set launch quantize: when locates, Stop and cue jumps happen while playing.\n\nSaved with the project. See LaunchQuantize.\n\nExample (Jumps wait for the next bar): {\"quantize\":\"1bar\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "quantize": {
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
      },
      "required": [
        "quantize"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "cues_list",
    "method": "cues.list",
    "description": "The cue list, in play order, and where the playhead is in it.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "cues_add",
    "method": "cues.add",
    "description": "Add another cue for a marker (to play its section again).\n\nUndoable. Every marker already has a cue of its own (adding a marker adds it), so this adds a repeat. It ends at the next marker in time unless given an end, and goes on to the next cue unless given another follow action.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Cue the verse): {\"marker\":\"m1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "marker": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker it starts at."
        },
        "index": {
          "type": "integer",
          "minimum": 0,
          "description": "Where in the list (0 is first); left out to add it at the end."
        },
        "follow": {
          "type": "string",
          "enum": [
            "next",
            "stop",
            "wait",
            "loop"
          ],
          "description": "What happens at its end."
        },
        "wait": {
          "type": "number",
          "minimum": 0,
          "maximum": 3600,
          "description": "Seconds before the next cue plays, for follow wait (up to an hour)."
        },
        "end": {
          "type": [
            "string",
            "null"
          ],
          "maxLength": 64,
          "description": "The marker it ends at; null or left out for the next marker in time."
        },
        "name": {
          "type": [
            "string",
            "null"
          ],
          "minLength": 1,
          "maxLength": 200,
          "description": "Its own name; null or left out to use the marker's."
        },
        "skip": {
          "type": "boolean",
          "description": "Skip it: it stays in the list, but Go and follow actions pass over it."
        },
        "loopFrom": {
          "type": [
            "integer",
            "null"
          ],
          "minimum": 0,
          "maximum": 9999,
          "description": "For follow loop: the first bar to vamp, counted from 1 (the bar its marker is in) on the first clock. Give loopTo with it; null or 0 with loopTo null or 0 loops the whole cue."
        },
        "loopTo": {
          "type": [
            "integer",
            "null"
          ],
          "minimum": 0,
          "maximum": 9999,
          "description": "For follow loop: the last bar to vamp, included; at or after loopFrom."
        }
      },
      "required": [
        "marker"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "cues_update",
    "method": "cues.update",
    "description": "Change a cue's marker, end, name, follow action, wait or skip.\n\nUndoable. Only the fields given change. A marker left with no cue gets a fresh one, after the cue of the marker before it in time.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value; 1010 Show-safe mode is on.\n\nExample (Stop after the verse, wait 4 seconds, then play on): {\"id\":\"q1\",\"follow\":\"wait\",\"wait\":4}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "description": "The cue.",
          "minLength": 1,
          "maxLength": 64
        },
        "marker": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The marker it starts at."
        },
        "follow": {
          "type": "string",
          "enum": [
            "next",
            "stop",
            "wait",
            "loop"
          ],
          "description": "What happens at its end."
        },
        "wait": {
          "type": "number",
          "minimum": 0,
          "maximum": 3600,
          "description": "Seconds before the next cue plays, for follow wait (up to an hour)."
        },
        "end": {
          "type": [
            "string",
            "null"
          ],
          "maxLength": 64,
          "description": "The marker it ends at; null or left out for the next marker in time."
        },
        "name": {
          "type": [
            "string",
            "null"
          ],
          "minLength": 1,
          "maxLength": 200,
          "description": "Its own name; null or left out to use the marker's."
        },
        "skip": {
          "type": "boolean",
          "description": "Skip it: it stays in the list, but Go and follow actions pass over it."
        },
        "loopFrom": {
          "type": [
            "integer",
            "null"
          ],
          "minimum": 0,
          "maximum": 9999,
          "description": "For follow loop: the first bar to vamp, counted from 1 (the bar its marker is in) on the first clock. Give loopTo with it; null or 0 with loopTo null or 0 loops the whole cue."
        },
        "loopTo": {
          "type": [
            "integer",
            "null"
          ],
          "minimum": 0,
          "maximum": 9999,
          "description": "For follow loop: the last bar to vamp, included; at or after loopFrom."
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "cues_remove",
    "method": "cues.remove",
    "description": "Remove a cue (its marker stays).\n\nUndoable. Removing a marker's last cue removes the marker too, since a marker and its cue are one thing; use skip to leave a section out without removing it.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Remove a cue): {\"id\":\"q1\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "description": "The cue.",
          "minLength": 1,
          "maxLength": 64
        }
      },
      "required": [
        "id"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "cues_move",
    "method": "cues.move",
    "description": "Move a cue to another place in the play order.\n\nUndoable.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1010 Show-safe mode is on.\n\nExample (Play the chorus first): {\"id\":\"q2\",\"index\":0}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "id": {
          "type": "string",
          "description": "The cue.",
          "minLength": 1,
          "maxLength": 64
        },
        "index": {
          "type": "integer",
          "minimum": 0,
          "description": "Its new place (0 is first)."
        }
      },
      "required": [
        "id",
        "index"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "cues_fromMarkers",
    "method": "cues.fromMarkers",
    "description": "Put the cue list in timeline order.\n\nUndoable. One cue per marker in time order, each keeping the follow action, wait and skip of that marker's first cue; repeats are dropped.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1010 Show-safe mode is on.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "cues_get",
    "method": "cues.get",
    "description": "Where the playhead is in the cue list.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "cues_go",
    "method": "cues.go",
    "description": "Go: the one button for playing a cue list.\n\nStopped, it plays the current cue (or the first). While a wait counts down, it plays the next cue now. While playing, it queues the next cue for the end of this one, which also ends a loop and skips a stop.\n\nCan fail with: 1004 Invalid value.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "cues_jump",
    "method": "cues.jump",
    "description": "Go to a cue: now, at the next bar, or at the end of the cue playing.\n\nWhile stopped it goes there at once, and plays if play is true (otherwise it stands ready there for Go). A queued jump can be dropped with cues.cancel.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Stand ready at the chorus): {\"cue\":\"q2\",\"play\":false}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "cue": {
          "type": "string",
          "description": "The cue.",
          "minLength": 1,
          "maxLength": 64
        },
        "when": {
          "type": "string",
          "enum": [
            "now",
            "bar",
            "end"
          ],
          "description": "now (the default), bar (the next bar line of the first clock) or end (of the cue playing)."
        },
        "play": {
          "type": "boolean",
          "description": "Start playing when stopped (default true)."
        }
      },
      "required": [
        "cue"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "cues_cancel",
    "method": "cues.cancel",
    "description": "Drop a queued jump and stop a wait from playing.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "drums_get",
    "method": "drums.get",
    "description": "A drum rack's kit: its pads, what each plays, how it sounds and what it is doing.\n\nDrum machine tracks hold a drum rack with synthesized drums, drum rack tracks one with pads for samples; any track can hold one (slots.set kind drums). Each pad has a note, a name, a colour, a source and its sound values. light, hits and playing say what it is doing now, for pad controller lights.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (The kick is pad 0, bottom-left): {\"track\":\"bells\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot holding the drum rack; leave out for the track's first."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": true,
      "openWorldHint": false
    }
  },
  {
    "name": "drums_set",
    "method": "drums.set",
    "description": "Give a drum rack a whole kit: a built-in kit, a folder of samples or a kit of your own.\n\nGive one of preset (a kit from drums.catalog), folder (a folder of WAV files: one per pad, by the note in its name such as \"36 kick.wav\", else in name order) or kit (pads as drums.get gives them). A drum rack already in the slot stays loaded, so sounds ringing go on; with none there, one is put in. Sound values set by hand stay unless reset is true (presets and folders always start fresh). One undo step.\n\nRefused while show-safe mode is on (show.set).\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Load the punchy kit): {\"track\":\"bells\",\"preset\":\"punch\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot holding the drum rack; leave out for the track's first."
        },
        "preset": {
          "type": "string",
          "maxLength": 40,
          "description": "A built-in kit's id."
        },
        "folder": {
          "type": "string",
          "maxLength": 4096,
          "description": "A folder of WAV files on this computer (local only)."
        },
        "kit": {
          "type": "object",
          "additionalProperties": false,
          "properties": {
            "name": {
              "type": "string",
              "maxLength": 200
            },
            "banks": {
              "type": "integer",
              "minimum": 1,
              "maximum": 8
            },
            "volume": {
              "type": "number",
              "minimum": -60,
              "maximum": 6
            },
            "pads": {
              "type": "array",
              "maxItems": 128,
              "items": {
                "type": "object",
                "additionalProperties": false,
                "properties": {
                  "note": {
                    "type": "integer",
                    "minimum": 0,
                    "maximum": 127,
                    "description": "The MIDI note that plays the pad."
                  },
                  "name": {
                    "type": "string",
                    "maxLength": 200,
                    "description": "Its name; empty shows the voice's or file's name."
                  },
                  "colour": {
                    "type": "string",
                    "maxLength": 7,
                    "description": "#rrggbb; empty picks the voice's colour."
                  },
                  "source": {
                    "type": "string",
                    "enum": [
                      "empty",
                      "synth",
                      "sample"
                    ],
                    "description": "What the pad plays."
                  },
                  "model": {
                    "type": "string",
                    "maxLength": 40,
                    "description": "Synth pads: the drum voice (see drums.catalog)."
                  },
                  "character": {
                    "type": "string",
                    "enum": [
                      "analog",
                      "punch",
                      "tight",
                      "digital",
                      "vintage"
                    ],
                    "description": "Synth pads: the voice's flavour, modeled on classic machines. analog: deep, boomy early-80s analog; punch: harder, brighter late-80s analog; tight: a small snappy analog box; digital: early sampled drums with an 8-bit edge; vintage: a 1970s preset rhythm box."
                  },
                  "path": {
                    "type": "string",
                    "maxLength": 4096,
                    "description": "Sample pads: a WAV file on this computer."
                  },
                  "choke": {
                    "type": "integer",
                    "minimum": 0,
                    "maximum": 16,
                    "description": "Choke group: pads in the same group (1-16) cut each other off, like open and closed hats. 0 for none."
                  },
                  "mode": {
                    "type": "string",
                    "enum": [
                      "oneshot",
                      "gate"
                    ],
                    "description": "oneshot rings out; gate stops at note off (samples)."
                  },
                  "mute": {
                    "type": "boolean",
                    "description": "A muted pad does not play."
                  },
                  "tune": {
                    "type": "number",
                    "minimum": -24,
                    "maximum": 24,
                    "description": "Semitones up or down. For noisy drums it moves the filters."
                  },
                  "decay": {
                    "type": "number",
                    "minimum": 0,
                    "maximum": 1,
                    "description": "How long it rings. Synth voices: 0.5 is the voice's own length, 0 very short, 1 about four times longer. Samples: 1 plays to the end, lower fades out sooner."
                  },
                  "tone": {
                    "type": "number",
                    "minimum": 0,
                    "maximum": 1,
                    "description": "Dark (0) to bright (1). Samples: a low-pass below 0.5, a high-pass above."
                  },
                  "snap": {
                    "type": "number",
                    "minimum": 0,
                    "maximum": 1,
                    "description": "The attack: a kick's click, a snare's crack. Samples: above 0.5 a louder transient, below a softer attack."
                  },
                  "noise": {
                    "type": "number",
                    "minimum": 0,
                    "maximum": 1,
                    "description": "Noise mixed into the sound (snares: more snares, less drum)."
                  },
                  "drive": {
                    "type": "number",
                    "minimum": 0,
                    "maximum": 1,
                    "description": "Saturation, from clean to crunchy."
                  },
                  "pan": {
                    "type": "number",
                    "minimum": -1,
                    "maximum": 1,
                    "description": "-1 left, 0 centre, 1 right."
                  },
                  "level": {
                    "type": "number",
                    "minimum": -60,
                    "maximum": 6,
                    "description": "Level in dB."
                  },
                  "velocity": {
                    "type": "number",
                    "minimum": 0,
                    "maximum": 1,
                    "description": "How much how hard a pad is hit counts: 0 always full, 1 fully by velocity."
                  },
                  "start": {
                    "type": "number",
                    "minimum": 0,
                    "maximum": 0.95,
                    "description": "Samples: where playing starts, as a fraction of the file."
                  },
                  "effects": {
                    "type": "array",
                    "maxItems": 8,
                    "items": {
                      "type": "object",
                      "additionalProperties": false,
                      "required": [
                        "kind"
                      ],
                      "description": "An audio effect on one drum pad: what slots.set would load into an insert slot.",
                      "properties": {
                        "kind": {
                          "type": "string",
                          "enum": [
                            "builtin",
                            "faust",
                            "plugin",
                            "wasm",
                            "clap",
                            "rack"
                          ],
                          "description": "As for slots.set. Only audio effects go on a pad."
                        },
                        "name": {
                          "type": "string",
                          "maxLength": 200,
                          "description": "Built-in name, or a display name for Faust code or a WebAssembly module."
                        },
                        "code": {
                          "type": "string",
                          "maxLength": 1000000,
                          "description": "Faust source code, a WebAssembly module in base64, or a rack's JSON."
                        },
                        "path": {
                          "type": "string",
                          "maxLength": 4096,
                          "description": "A .dsp, .wasm or .clap file. Only from programs on this computer."
                        },
                        "pluginId": {
                          "type": "string",
                          "maxLength": 1000,
                          "description": "The plugin's identifier, for kind plugin or clap."
                        },
                        "sandbox": {
                          "type": "boolean",
                          "description": "For plugins: run it in its own process."
                        }
                      }
                    },
                    "description": "The pad's own effects, in order; this list replaces the one it has ([] takes them all away). An effect that stays in the list is kept loaded with its values. See docs/DRUMS.md."
                  }
                },
                "description": "Pad settings to change; leave out what stays."
              }
            }
          },
          "description": "The kit: name, banks (1-8), volume and pads."
        },
        "reset": {
          "type": "boolean",
          "description": "Drop sound values set by hand, so the kit's own play."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "drums_setPad",
    "method": "drums.setPad",
    "description": "Change one pad: what it plays, its note, name, colour, choke group or sound.\n\nLeave out what stays. Sound values (tune ... start) are the slot's parameters, so they change like mixer.setParameter (and stop automation of them from playing until re-enabled, as any hand move does). Giving a source of sample with a path, or of synth with a model, starts the pad from that voice's own sound unless sound values are given too. A path is local only. effects replaces the pad's own effect chain; each effect passes the same checks as slots.set.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Rename the clap and put it in choke group 2): {\"track\":\"bells\",\"pad\":3,\"change\":{\"name\":\"Big clap\",\"choke\":2}}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot holding the drum rack; leave out for the track's first."
        },
        "pad": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The pad's index from 0."
        },
        "change": {
          "type": "object",
          "additionalProperties": false,
          "properties": {
            "note": {
              "type": "integer",
              "minimum": 0,
              "maximum": 127,
              "description": "The MIDI note that plays the pad."
            },
            "name": {
              "type": "string",
              "maxLength": 200,
              "description": "Its name; empty shows the voice's or file's name."
            },
            "colour": {
              "type": "string",
              "maxLength": 7,
              "description": "#rrggbb; empty picks the voice's colour."
            },
            "source": {
              "type": "string",
              "enum": [
                "empty",
                "synth",
                "sample"
              ],
              "description": "What the pad plays."
            },
            "model": {
              "type": "string",
              "maxLength": 40,
              "description": "Synth pads: the drum voice (see drums.catalog)."
            },
            "character": {
              "type": "string",
              "enum": [
                "analog",
                "punch",
                "tight",
                "digital",
                "vintage"
              ],
              "description": "Synth pads: the voice's flavour, modeled on classic machines. analog: deep, boomy early-80s analog; punch: harder, brighter late-80s analog; tight: a small snappy analog box; digital: early sampled drums with an 8-bit edge; vintage: a 1970s preset rhythm box."
            },
            "path": {
              "type": "string",
              "maxLength": 4096,
              "description": "Sample pads: a WAV file on this computer."
            },
            "choke": {
              "type": "integer",
              "minimum": 0,
              "maximum": 16,
              "description": "Choke group: pads in the same group (1-16) cut each other off, like open and closed hats. 0 for none."
            },
            "mode": {
              "type": "string",
              "enum": [
                "oneshot",
                "gate"
              ],
              "description": "oneshot rings out; gate stops at note off (samples)."
            },
            "mute": {
              "type": "boolean",
              "description": "A muted pad does not play."
            },
            "tune": {
              "type": "number",
              "minimum": -24,
              "maximum": 24,
              "description": "Semitones up or down. For noisy drums it moves the filters."
            },
            "decay": {
              "type": "number",
              "minimum": 0,
              "maximum": 1,
              "description": "How long it rings. Synth voices: 0.5 is the voice's own length, 0 very short, 1 about four times longer. Samples: 1 plays to the end, lower fades out sooner."
            },
            "tone": {
              "type": "number",
              "minimum": 0,
              "maximum": 1,
              "description": "Dark (0) to bright (1). Samples: a low-pass below 0.5, a high-pass above."
            },
            "snap": {
              "type": "number",
              "minimum": 0,
              "maximum": 1,
              "description": "The attack: a kick's click, a snare's crack. Samples: above 0.5 a louder transient, below a softer attack."
            },
            "noise": {
              "type": "number",
              "minimum": 0,
              "maximum": 1,
              "description": "Noise mixed into the sound (snares: more snares, less drum)."
            },
            "drive": {
              "type": "number",
              "minimum": 0,
              "maximum": 1,
              "description": "Saturation, from clean to crunchy."
            },
            "pan": {
              "type": "number",
              "minimum": -1,
              "maximum": 1,
              "description": "-1 left, 0 centre, 1 right."
            },
            "level": {
              "type": "number",
              "minimum": -60,
              "maximum": 6,
              "description": "Level in dB."
            },
            "velocity": {
              "type": "number",
              "minimum": 0,
              "maximum": 1,
              "description": "How much how hard a pad is hit counts: 0 always full, 1 fully by velocity."
            },
            "start": {
              "type": "number",
              "minimum": 0,
              "maximum": 0.95,
              "description": "Samples: where playing starts, as a fraction of the file."
            },
            "effects": {
              "type": "array",
              "maxItems": 8,
              "items": {
                "type": "object",
                "additionalProperties": false,
                "required": [
                  "kind"
                ],
                "description": "An audio effect on one drum pad: what slots.set would load into an insert slot.",
                "properties": {
                  "kind": {
                    "type": "string",
                    "enum": [
                      "builtin",
                      "faust",
                      "plugin",
                      "wasm",
                      "clap",
                      "rack"
                    ],
                    "description": "As for slots.set. Only audio effects go on a pad."
                  },
                  "name": {
                    "type": "string",
                    "maxLength": 200,
                    "description": "Built-in name, or a display name for Faust code or a WebAssembly module."
                  },
                  "code": {
                    "type": "string",
                    "maxLength": 1000000,
                    "description": "Faust source code, a WebAssembly module in base64, or a rack's JSON."
                  },
                  "path": {
                    "type": "string",
                    "maxLength": 4096,
                    "description": "A .dsp, .wasm or .clap file. Only from programs on this computer."
                  },
                  "pluginId": {
                    "type": "string",
                    "maxLength": 1000,
                    "description": "The plugin's identifier, for kind plugin or clap."
                  },
                  "sandbox": {
                    "type": "boolean",
                    "description": "For plugins: run it in its own process."
                  }
                }
              },
              "description": "The pad's own effects, in order; this list replaces the one it has ([] takes them all away). An effect that stays in the list is kept loaded with its values. See docs/DRUMS.md."
            }
          },
          "description": "What to change."
        }
      },
      "required": [
        "track",
        "pad",
        "change"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "drums_hit",
    "method": "drums.hit",
    "description": "Play a pad now, as if it was struck: for pad controllers, phones and panels.\n\nGive pad (its index) or note. Velocity 0 releases a gate pad. Hits play at once and are not recorded; to record, send notes to the track's MIDI input instead.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (Hit the snare): {\"track\":\"bells\",\"pad\":2,\"velocity\":1}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "pad": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The pad's index from 0."
        },
        "velocity": {
          "type": "number",
          "minimum": 0,
          "maximum": 1,
          "description": "How hard, 0 to 1 (default 0.8); 0 releases."
        },
        "note": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "Play the pad on this note instead of naming the pad."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot holding the drum rack; leave out for the track's first."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "drums_lights",
    "method": "drums.lights",
    "description": "What every pad of a drum rack is doing, small enough to poll for controller lights.\n\nThe same as drums.pads events, for one rack, on demand.\n\nCan fail with: 1001 Not found; 1004 Invalid value.\n\nExample (All ready): {\"track\":\"bells\"}",
    "inputSchema": {
      "type": "object",
      "properties": {
        "track": {
          "type": "string",
          "minLength": 1,
          "maxLength": 64,
          "description": "The track's id."
        },
        "slot": {
          "type": "integer",
          "minimum": 0,
          "maximum": 127,
          "description": "The slot holding the drum rack; leave out for the track's first."
        }
      },
      "required": [
        "track"
      ],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  },
  {
    "name": "drums_catalog",
    "method": "drums.catalog",
    "description": "The drum voices, characters and built-in kits a drum rack offers.\n\nVoices are synthesized: each has a General MIDI note it starts on and a colour.",
    "inputSchema": {
      "type": "object",
      "properties": {},
      "required": [],
      "additionalProperties": false
    },
    "annotations": {
      "readOnlyHint": false,
      "destructiveHint": false,
      "openWorldHint": false
    }
  }
];

/** Every event the API sends. */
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
