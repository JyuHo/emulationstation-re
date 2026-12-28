//! The folder of the games, that the player can choose.

use crate::text::{sink, Append, Text};
use es_utils::disk;
use es_utils::games_folder::{keep_lost, Places};
use std::ffi::c_void;

/// `EsGamePlaces` of `es_rust_games_folder.h`.
#[repr(C)]
pub struct GamePlaces {
    home: Text,
    chosen: Text,
    usual: Text,
}

impl GamePlaces {
    /// # Safety
    /// The texts are valid.
    pub unsafe fn get(&self) -> Places<'_> {
        // SAFETY: guaranteed by the caller
        let (home, chosen, usual) =
            unsafe { (self.home.get(), self.chosen.get(), self.usual.get()) };
        Places {
            home,
            chosen,
            usual,
        }
    }
}

/// Gives the path of a folder of `es_systems.cfg`.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_games_folder(
    places: &GamePlaces,
    written: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&places.get().folder(written.get())) }
}

/// Gives the path of a game of a collection, if it is in the folder that the player chose.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_game(
    places: &GamePlaces,
    written: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let game = unsafe { places.get().game(written.get()) };
    if let Some(game) = &game {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(game) };
    }
    game.is_some()
}

/// Gives what a collection writes for a game, if the folder that the player chose changes it.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_written(
    places: &GamePlaces,
    game: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let written = unsafe { places.get().written(game.get()) };
    if let Some(written) = &written {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(written) };
    }
    written.is_some()
}

/// Gives the new content of a collection, with the games of the old one that are lost.
///
/// # Safety
/// The texts are valid, `is_lost` accepts `context`, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_keep_lost(
    old: Text,
    fresh: Text,
    context: *mut c_void,
    is_lost: unsafe extern "C" fn(context: *mut c_void, written: Text) -> bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe {
        let lost = |game: &[u8]| is_lost(context, game.into());
        sink(out, append)(&keep_lost(old.get(), fresh.get(), lost));
    }
}

/// Whether the folder is there and is not empty.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_folder_has_something(folder: Text) -> bool {
    // SAFETY: guaranteed by the caller
    disk::has_something(unsafe { folder.get() })
}

/// Gives the disks of Windows, as `C:`. Nothing on Linux.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_drives(out: *mut c_void, add: Append) {
    // SAFETY: guaranteed by the caller
    es_utils::os::drives().for_each(|drive| unsafe { sink(out, add)(&drive) });
}
