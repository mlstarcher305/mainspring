// The Rust example from docs/WASM.md (kept in step by tests/extensions/wasm.test.mjs).
// SPDX-License-Identifier: MIT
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
