//! The pictures and the videos of a game.

use crate::disk::cache;
use crate::text::{sink, Append, Text, Texts};
use es_utils::disk;
use es_utils::game_medias::{beside, has_other, is_own_picture, pictures, viewed, Shown};
use std::ffi::c_void;

fn exists(use_cache: bool) -> impl Fn(&[u8]) -> bool {
    move |path| {
        if use_cache {
            cache().state(path).exists
        } else {
            disk::state(path).exists
        }
    }
}

/// Gives the file of the folders of the system that goes with this game, if there is one.
///
/// # Safety
/// The texts are valid, and `append` takes `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_media_beside(
    folder: Text,
    name: Text,
    kind: Text,
    use_cache: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (folder, name, kind) = unsafe { (folder.get(), name.get(), kind.get()) };
    if let Some(path) = beside(folder, name, kind, exists(use_cache)) {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(&path) };
    }
}

/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_is_own_picture(game: Text, is_pico8: bool) -> bool {
    // SAFETY: guaranteed by the caller
    is_own_picture(unsafe { game.get() }, is_pico8)
}

/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_viewed(file: Text, draws_books: bool) -> Shown {
    // SAFETY: guaranteed by the caller
    viewed(unsafe { file.get() }, draws_books)
}

/// Gives the pictures that are there, among these files.
///
/// # Safety
/// The texts are valid, and `add` takes `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_media_pictures(
    files: Texts,
    use_cache: bool,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let (files, add) = unsafe { (files.get(), sink(out, add)) };
    pictures(&files, exists(use_cache)).for_each(add);
}

/// Whether one of these files is there, and is not a picture.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_has_other_media(files: Texts, use_cache: bool) -> bool {
    // SAFETY: guaranteed by the caller
    has_other(&unsafe { files.get() }, exists(use_cache))
}
