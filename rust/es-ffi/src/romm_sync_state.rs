//! The state of the last synchronization with a RomM server (`state.json`).

use crate::text::{sink, Append, Text};
use es_utils::romm_sync_state;
use std::ffi::c_void;

/// Gives the JSON of `state.json`.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sync_state_json(
    server: Text,
    mapping: Text,
    watermark: i64,
    games: i32,
    last_sync: Text,
    format: i32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (server, mapping, last_sync) = unsafe { (server.get(), mapping.get(), last_sync.get()) };
    let state = romm_sync_state::State {
        server: server.to_vec(),
        mapping: mapping.to_vec(),
        watermark,
        games,
        last_sync: last_sync.to_vec(),
        format,
    };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&romm_sync_state::state_json(&state));
}
