#!/bin/sh
# Rebuilds the WebAssembly modules in modules/wasm and tests/wasm. Needs clang
# and wasm-ld with the wasm32 target (on a Mac: brew install llvm lld). The
# .wasm files are committed, so building Signalbox does not need this.
# SPDX-License-Identifier: AGPL-3.0-or-later
set -e
cd "$(dirname "$0")/.."
CC=${CC:-clang}
for src in modules/wasm/*.c tests/wasm/*.c extensions/midi-effects-pack/modules/*.c; do
  out="${src%.c}.wasm"
  flags="-Wl,--no-entry"
  case "$src" in *imports.c) flags="$flags -Wl,--allow-undefined" ;; esac
  $CC --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--export-memory $flags -o "$out" "$src"
  echo "built $out ($(wc -c < "$out") bytes)"
done
# The Rust example from docs/WASM.md (needs rustup target add wasm32-unknown-unknown).
if command -v cargo >/dev/null; then
  (cd tests/wasm/rust-gain && cargo build --release --target wasm32-unknown-unknown -q &&
   cp target/wasm32-unknown-unknown/release/rust_gain.wasm ../rust-gain.wasm && rm -rf target Cargo.lock)
  echo "built tests/wasm/rust-gain.wasm"
fi
