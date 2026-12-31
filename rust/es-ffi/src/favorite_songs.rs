//! The favorite songs of the user.

use crate::text::{sink, Append, Text, Texts};
use es_utils::favorite_songs as songs;
use std::ffi::c_void;

/// Gives the path and the name of each song of the file.
///
/// # Safety
/// The text is valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_favorite_songs(
    content: Text,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, path: Text, name: Text),
) {
    // SAFETY: guaranteed by the caller
    for (path, name) in songs::read(unsafe { content.get() }) {
        // SAFETY: guaranteed by the caller
        unsafe { add(context, path.into(), name.into()) };
    }
}

/// Gives the new content of the file. False if the song already is as asked: nothing is given.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_favorite_songs_change(
    content: Text,
    path: Text,
    name: Text,
    is_favorite: bool,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (content, path, name) = unsafe { (content.get(), path.get(), name.get()) };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    let changed = songs::change(content, path, name, is_favorite);
    changed.is_some_and(|changed| {
        out(&changed);
        true
    })
}

/// Gives the places of the songs in the order of their names.
///
/// # Safety
/// The texts are valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_songs_order(
    names: Texts,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, place: usize),
) {
    // SAFETY: guaranteed by the caller
    for place in songs::order(&unsafe { names.get() }) {
        // SAFETY: guaranteed by the caller
        unsafe { add(context, place) };
    }
}

/// The name of a song without its extension.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_song_name(path: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (path, mut out) = unsafe { (path.get(), sink(out, append)) };
    out(songs::song_name(path));
}

/// Whether a song is among the given paths.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_favorite_has(paths: Texts, path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (paths, path) = unsafe { (paths.get(), path.get()) };
    songs::has_song(paths.into_iter(), path)
}
