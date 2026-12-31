//! Which games the background hasher queues, and the progress of its notification.

use crate::text::{sink, Append, Text};
use es_utils::hasher;
use std::ffi::c_void;

/// The percentage of the queue that is done, before the game at the front is taken.
#[no_mangle]
pub extern "C" fn es_hasher_progress(remaining: usize, total: usize) -> i32 {
    hasher::progress(remaining, total)
}

/// The work that a game needs: bit 0 for its CRC32, bit 1 for its RetroAchievements hash.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_hasher_game_work(
    kind: u32,
    force: bool,
    is_remote: bool,
    crc32: Text,
    cheevos_hash: Text,
    path: Text,
) -> u32 {
    // SAFETY: guaranteed by the caller
    let (crc32, cheevos_hash, path) = unsafe { (crc32.get(), cheevos_hash.get(), path.get()) };
    u32::from(hasher::game_work(
        kind,
        force,
        is_remote,
        crc32,
        cheevos_hash,
        path,
    ))
}

/// Whether the hasher looks at a system.
#[no_mangle]
pub extern "C" fn es_hasher_system_selected(
    kind: u32,
    netplay_supported: bool,
    cheevos_supported: bool,
    passes_filter: bool,
    is_group: bool,
    is_collection: bool,
    is_game_system: bool,
    has_root: bool,
    is_group_child: bool,
    is_hidden: bool,
    is_visible: bool,
) -> bool {
    hasher::system_selected(
        kind,
        netplay_supported,
        cheevos_supported,
        passes_filter,
        is_group,
        is_collection,
        is_game_system,
        has_root,
        is_group_child,
        is_hidden,
        is_visible,
    )
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_hasher_format_name(
    system: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (system, name) = unsafe { (system.get(), name.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&hasher::format_name(system, name)) }
}

/// The hash of a game in upper case.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_hasher_uppercase_hash(hash: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let hash = hasher::uppercase_hash(unsafe { hash.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&hash) }
}

/// The number of threads that hash the games.
#[no_mangle]
pub extern "C" fn es_hasher_thread_count(hardware: u32) -> u32 {
    hasher::thread_count(hardware)
}
