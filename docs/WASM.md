# WebAssembly audio modules

A WebAssembly module is an instrument or an effect compiled to a `.wasm` file.
Signalbox runs it inside a sandbox on the audio thread, so you can write DSP in
C, C++, Rust, Zig or anything else that targets `wasm32`, and share the file
without the worry that comes with a native plugin. A module can only touch its
own memory. It cannot open files, use the network, or call into Signalbox.

Faust modules (see [faust-modules.md](faust-modules.md)) are still the easiest
way to write DSP. Use WebAssembly when you want a general-purpose language,
an existing C or Rust DSP library, or code an agent can write and compile
without the Faust toolchain.

## Loading a module

Put it in a slot with `slots.set`, using `kind: "wasm"`:

```js
// An effect in insert slot 1, from a file on this computer.
await sb.slots.set({ track: 'bells', slot: 1, kind: 'wasm', path: '/path/to/gain.wasm' });

// An instrument in slot 0, sent as base64 (works from another machine too).
const code = readFileSync('pluck.wasm').toString('base64');
await sb.slots.set({ track: 'keys', slot: 0, kind: 'wasm', code });
```

- `path` is accepted only from callers on the same computer, like Faust paths.
  `code` (base64, up to about 750 KB of module) works from anywhere.
- A module loaded from `path` reloads by itself when the file changes, so a
  compile-on-save loop hears every change within half a second. Set
  `"watch": false` on the slot in the project file to turn that off.
- The module's parameters show up in `mixer.parameters`, can be set with
  `mixer.setParameter` and automated like any other slot's.
- `capabilities` from `app.info` includes `"wasm"` when the build has the
  runtime (on by default; CMake option `SIGNALBOX_WITH_WASM`).
- Projects save the spec as given: a `path` slot saves the path, a `code` slot
  saves the code.

## The module ABI

A module exports a few functions with fixed names. Only two are required.

| Export | Signature | Required | What it does |
|---|---|---|---|
| `memory` | memory | yes | The module's linear memory (export it; `-Wl,--export-memory`). |
| `sb_buffer` | `(i32 channel) -> i32` | yes | Address of the module's float buffer for channel 0 (left) or 1 (right). Each holds at least the host's block size (4096 floats is always enough). |
| `sb_process` | `(i32 frames)` | yes | Process `frames` samples in place in both buffers. An effect reads and overwrites them; an instrument just writes. |
| `sb_init` | `(f64 sampleRate, i32 maxBlock) -> i32` | no | Called before audio starts and again when the sample rate changes. Return 0 for success; anything else refuses the load. |
| `sb_meta` | `() -> i32` | no | Address of a zero-terminated JSON string describing the module (below). |
| `sb_set_param` | `(i32 index, f32 value)` | no | Set parameter `index` (its position in `params`). Called on the audio thread, between blocks. |
| `sb_midi` | `(i32 status, i32 data1, i32 data2, i32 frame)` | no | One MIDI message, `frame` samples into the next `sb_process` call. |
| `sb_time` | `(f64 bpm, f64 quarter, i32 playing)` | no | The track's own clock at the start of each block: tempo, position in quarters, and whether it is playing. |
| `sb_harmony` | `(i32 keyRoot, i32 keyMask, i32 chordRoot, i32 chordMask)` | no | The clock's key and the chord playing at the start of each block, after `sb_time`. A root is 0 (C) to 11 (B); a mask has one bit per semitone above the root (bit 0 is the root, so a major triad is `0x91`). A mask of 0 means there is no key, or no chord, here. See [KEYS.md](KEYS.md) and [CHORDS.md](CHORDS.md). |
| `sb_latency` | `() -> i32` | no | Samples of delay the module adds; the mixer compensates for it. |

The `sb_meta` JSON:

```json
{
  "name": "Wasm pluck",
  "instrument": true,
  "params": [
    { "id": "damping", "name": "Sustain", "min": 0.9, "max": 0.9999, "default": 0.996 }
  ]
}
```

- `name` is what the slot shows. Without it the file name is used.
- `instrument: true` makes it an instrument: it goes in slot 0 (a load into an
  insert slot moves it there, as for any instrument), receives the track's
  MIDI, and its output replaces the track's audio.
- `params` ids should stay the same between versions of the module, because
  automation and saved values find parameters by id.
- A parameter may say what its number is in with `"unit": "ms"` (or Hz, dB, %,
  st ...); the unit is shown after the value on the device card and comes back
  from `mixer.parameters` and `midifx.list`. The value is already in that
  unit: 25 with unit ms is 25 ms, 50 with unit % is 50%.
- `"mid": 632` puts that value at the middle of the knob, for a range heard
  as ratios (a frequency from 20 to 20000). Controllers and automation lanes
  follow it too.

Rules the host enforces:

- **No imports.** A module that imports any function is refused with a message
  that names the import. Build with `-nostdlib` (C) or for
  `wasm32-unknown-unknown` (Rust). `libm` functions such as `sinf` are not
  available unless you compile them in.
- **Traps stop the module.** An out-of-bounds access, `unreachable`, divide by
  zero or a stack overflow stops that instance for good: an instrument goes
  silent and an effect passes audio through unchanged. Saving the file again
  (or calling `slots.set` again) loads a fresh instance.
- **CPU guard.** A module that runs too slowly is bypassed for CPU like any
  other slot (see `bypassedForCpu` in the slot state).
- Audio is processed in blocks of at most the host block size. The host keeps a
  64 KB stack per instance; large arrays belong in static memory, not on the
  stack.

The runtime is the [WebAssembly Micro Runtime](https://github.com/bytecodealliance/wasm-micro-runtime)
(WAMR 2.4.6, Apache-2.0 with LLVM exception) in its fast interpreter, with
bounds checked in software. An interpreter is several times slower than
native code: fine for synths, filters and delays, but heavy convolution or
large FFTs are better in Faust or a plugin for now.

## MIDI effects

A module can be a MIDI effect instead: it sits in a track's MIDI-effect chain,
in front of the instrument, and changes notes rather than audio (see
[MIDI-EFFECTS.md](MIDI-EFFECTS.md)). Say `"midiEffect": true` in `sb_meta`
and export these instead of `sb_buffer` and `sb_process`:

| Export | Signature | What it does |
|---|---|---|
| `sb_midi` | `(i32 status, i32 data1, i32 data2, i32 frame)` | One message coming in, `frame` samples into the block. Required. |
| `sb_process_midi` | `(i32 frames) -> i32` | Called after the block's messages: write what should play and return how many events you wrote. Required. |
| `sb_midi_out` | `() -> i32` | Address of up to 512 events of four `i32` each: status, data1, data2, frame. Required. |

`sb_time`, `sb_harmony`, `sb_init`, `sb_set_param` and `sb_meta` work as for audio modules,
and a parameter in `params` may carry `"choices": ["Up", "Down"]` to show as a
list. Anything a MIDI effect does not write is gone, so pass on what you
leave alone (controllers, pitch bend). If it traps, notes pass through.

[modules/wasm/signalbox-midi.h](../modules/wasm/signalbox-midi.h) has
`sb_send()` and `sb_sent()` for the output buffer. The
[MIDI effects pack](../extensions/midi-effects-pack/) has twenty-three short
examples: Transpose, Velocity, Chance (which leaves notes out by chance and keeps track of which, so no
note-off goes astray), Ratchet, Strum, Key range, One note, Lay back (which holds every note back by its own amount and ends it as late as it began), Euclid (which reads the clock's place from `sb_time` to play held keys on a rhythm), Accent (which uses the same place to tell strong steps from weak ones), Swing (which uses it to hold back the notes on off steps), In key (which reads the key from `sb_harmony` to add notes so many steps of it away), Legato (which keeps each note until the next begins), Pedal (which adds one note of its own while keys are held), Mirror (which remembers what each key was turned into so its note-off ends the same note), Bounce (which sends everything through one queue so its output is in the order it sounds), Trill (which walks through each block in time order, what came in and its own turns together), Grace (which holds each note back behind a note of its own and ends it as late as it began), Voices (which ends a sounding note to make room and then swallows that key's own note-off), Run (which counts samples across blocks to tell a chord from a tune), Hold (which keeps notes sounding after their keys are let go), Note echo (which holds notes back and plays
them later, on the track's tempo) and Chord tones (which reads the key and
chords with `sb_harmony`).

## Writing one in C

Copy [modules/wasm/signalbox.h](../modules/wasm/signalbox.h) next to your
source. It defines `SB_EXPORT` and the two channel buffers. The whole gain and
pan effect in [modules/wasm/gain.c](../modules/wasm/gain.c) is 30 lines:

```c
#include "signalbox.h"

static float gain = 1.0f;

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Gain\",\"params\":[{\"id\":\"gain\",\"name\":\"Gain\",\"min\":0,\"max\":2,\"default\":1}]}";
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    if (index == 0) gain = value;
}

SB_EXPORT("sb_process") void sb_process(int frames) {
    for (int i = 0; i < frames; i++) {
        sb_io[0][i] *= gain;
        sb_io[1][i] *= gain;
    }
}
```

Build it with clang and wasm-ld (on a Mac: `brew install llvm lld`):

```sh
clang --target=wasm32 -O2 -nostdlib -fno-builtin \
  -Wl,--no-entry -Wl,--export-memory -o gain.wasm gain.c
```

[modules/wasm/pluck.c](../modules/wasm/pluck.c) is a polyphonic
plucked-string instrument that shows `sb_init`, `sb_midi` and an
`instrument: true` module.

### Playing in tune: bends per channel

Signalbox plays [tunings](TUNING.md) and [notes with their own bends](MPE.md) the way MPE does: such a note
arrives on a MIDI channel of its own (2 to 16) together with a pitch bend for that channel. An instrument
that ignores bends plays those notes at the nearest key, which is out of tune. To follow them, copy
[modules/wasm/signalbox-bends.h](../modules/wasm/signalbox-bends.h) beside `signalbox.h`:

```c
#include "signalbox-bends.h"

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    if ((status & 0xF0) == 0x90 && data2 > 0) { start_note(data1, status & 0x0F); return; }
    const int bent = sb_bends_midi(status, data1, data2);   // -1: no pitch changed; 0: every note; else that channel
    if (bent >= 0) retune_notes_on(bent);
}
// A note's frequency: 440.0 * sb_pitch_ratio(note - 69 + sb_bend_semitones(channel))
```

Remember the channel each note came on. Channel 1 bends every note by two semitones at full throw, as
keyboards expect; the others bend 48 semitones unless the host sends another range, which the helper reads.
The pluck does exactly this. `tools/build-wasm-modules.sh` rebuilds every module
in the repository.

## Writing one in Rust

```toml
# Cargo.toml
[package]
name = "rust-gain"
version = "0.1.0"
edition = "2021"

[lib]
crate-type = ["cdylib"]

[profile.release]
opt-level = 3
panic = "abort"
```

```rust
// src/lib.rs
#![no_std]
use core::panic::PanicInfo;

#[panic_handler]
fn panic(_: &PanicInfo) -> ! { core::arch::wasm32::unreachable() }

static mut IO: [[f32; 4096]; 2] = [[0.0; 4096]; 2];
static mut GAIN: f32 = 1.0;

#[no_mangle]
pub extern "C" fn sb_buffer(channel: i32) -> *mut f32 {
    unsafe { IO[(channel & 1) as usize].as_mut_ptr() }
}

#[no_mangle]
pub extern "C" fn sb_meta() -> *const u8 {
    b"{\"name\":\"Rust gain\",\"params\":[{\"id\":\"gain\",\"min\":0,\"max\":2,\"default\":1}]}\0".as_ptr()
}

#[no_mangle]
pub extern "C" fn sb_set_param(index: i32, value: f32) {
    if index == 0 { unsafe { GAIN = value } }
}

#[no_mangle]
pub extern "C" fn sb_process(frames: i32) {
    unsafe {
        for c in 0..2 {
            for s in &mut IO[c][..frames as usize] { *s *= GAIN; }
        }
    }
}
```

```sh
rustup target add wasm32-unknown-unknown
cargo build --release --target wasm32-unknown-unknown
# target/wasm32-unknown-unknown/release/rust_gain.wasm
```

A panic becomes `unreachable`, which stops the module (see Traps above).

## A tight edit loop

1. Load the module by `path` into a slot and press play.
2. Edit the source; rebuild on save (`fswatch gain.c | xargs -n1 -I{} sh -c 'clang ...'`,
   `cargo watch -x 'build --release --target wasm32-unknown-unknown'`, or your
   editor's build task).
3. Signalbox notices the new file and swaps the module in. Parameter values set
   through the mixer are re-applied.

If the build is refused, the slot's `error` (in `tracks.get` and the
`slot.changed` event) says why, for example which import it found.

## Tests

- `ctest -R wasm.modules` runs the C++ tests (tests/wasm_tests.cpp): gain and
  pan, the pluck instrument under MIDI, parameters, refusing imports, and a
  trapping module going silent.
- `node --test tests/extensions/wasm.test.mjs` loads modules through the API
  into a running signalboxd, checks their parameters and the hot reload.
