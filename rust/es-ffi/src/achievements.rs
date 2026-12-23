//! The games that `RetroAchievements` knows.

use crate::text::Text;
use es_utils::achievements::hashes;
use std::ffi::c_void;

/// Gives the hashes of the official games to `add`, with the numbers of the games.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_achievements_hashes(
    official: Text,
    library: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, game: i32, hash: Text),
) {
    // SAFETY: guaranteed by the caller
    for (hash, game) in unsafe { hashes(official.get(), library.get()) } {
        // SAFETY: guaranteed by the caller; `add` copies the hash
        unsafe { add(out, game, hash[..].into()) }
    }
}
