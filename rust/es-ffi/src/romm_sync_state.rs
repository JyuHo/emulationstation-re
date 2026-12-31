//! The state of the last synchronization with a RomM server (`state.json`).

use crate::text::Text;
use es_utils::os::OsStrExt;
use es_utils::romm_sync_state;
use std::ffi::OsStr;
use std::path::Path;

/// Writes `state.json`.
///
/// # Safety
/// The path and the texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sync_state_write(
    file: Text,
    server: Text,
    mapping: Text,
    watermark: i64,
    games: i32,
    last_sync: Text,
    format: i32,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (file, server, mapping, last_sync) =
        unsafe { (file.get(), server.get(), mapping.get(), last_sync.get()) };
    let state = romm_sync_state::State {
        server: server.to_vec(),
        mapping: mapping.to_vec(),
        watermark,
        games,
        last_sync: last_sync.to_vec(),
        format,
    };
    romm_sync_state::write_state(Path::new(OsStr::from_bytes(file)), &state)
}
