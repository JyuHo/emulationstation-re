//! The synchronization of the library of `RomM`, in the background.

use crate::romm_server::RommHost;
use crate::text::{sink, Append};
use es_utils::romm_library as library;
use es_utils::romm_work;
use std::ffi::c_void;

/// At the start of ES: synchronizes if a server is paired.
#[no_mangle]
pub extern "C" fn es_romm_library_start(host: &'static RommHost) {
    library::start(host);
}

/// False if it is already being done.
#[no_mangle]
pub extern "C" fn es_romm_library_request(host: &'static RommHost) -> bool {
    library::request(host)
}

/// It stops a little later.
#[no_mangle]
pub extern "C" fn es_romm_library_cancel() {
    library::cancel();
}

/// Stops it, and waits for its end.
#[no_mangle]
pub extern "C" fn es_romm_library_stop() {
    library::stop();
}

#[no_mangle]
pub extern "C" fn es_romm_library_is_running() -> bool {
    library::is_running()
}

/// What to show to the player.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_library_status(out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&library::status()) }
}

/// The work in the background waits while a game runs.
#[no_mangle]
pub extern "C" fn es_romm_set_game_running(is_running: bool) {
    romm_work::set_game_running(is_running);
}
