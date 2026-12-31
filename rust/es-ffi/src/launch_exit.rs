//! What the exit code of a game says.

use es_utils::launch_exit;

/// The kind of an exit code (`EsLaunchExit`).
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_launch_exit(code: i32) -> u8 {
    launch_exit::exit(code) as u8
}
