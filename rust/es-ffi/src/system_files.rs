//! The files that describe the systems and their options, and what is needed to show a system.

use crate::disk::cache;
use crate::games_folder::GamePlaces;
use crate::text::{sink, Append, Text, Texts};
use es_utils::disk;
use es_utils::system_files::{additions, check, Described, Verdict};
use std::ffi::c_void;

/// Gives the files of these folders that add to the main one.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_additions(
    folders: Texts,
    prefix: Text,
    use_cache: bool,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let (folders, prefix) = unsafe { (folders.get(), prefix.get()) };
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add) };
    for file in additions(&folders, prefix, use_cache.then(cache)) {
        add(&file);
    }
}

#[repr(C)]
pub struct DescribedSystem {
    name: Text,
    /// As `es_systems.cfg` writes it.
    folder: Text,
    command: Text,
    has_extensions: bool,
}

/// Gives the folder of the games, and says whether the system can be shown.
///
/// # Safety
/// The texts are valid, and `append` accepts `folder`.
#[no_mangle]
pub unsafe extern "C" fn es_system_check(
    system: &DescribedSystem,
    places: &GamePlaces,
    needs_folder: bool,
    use_cache: bool,
    folder: *mut c_void,
    append: Append,
) -> Verdict {
    // SAFETY: guaranteed by the caller
    let (name, written, command, places) = unsafe {
        (
            system.name.get(),
            system.folder.get(),
            system.command.get(),
            places.get(),
        )
    };
    let games = places.folder(written);
    // SAFETY: guaranteed by the caller
    let mut give_folder = unsafe { sink(folder, append) };
    give_folder(&games);
    let described = Described {
        name,
        folder: &games,
        command,
        has_extensions: system.has_extensions,
    };
    let exists = |path: &[u8]| {
        if use_cache {
            cache().state(path).exists
        } else {
            disk::state(path).exists
        }
    };
    check(&described, &places, needs_folder, exists, || {
        disk::has_something(places.chosen)
    })
}
