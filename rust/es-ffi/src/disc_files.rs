//! The files that come with a game on discs.

use crate::text::{sink, Append, Text};
use es_utils::disc_files;
use std::ffi::c_void;

/// Whether the files with this extension, in small letters, name others.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_disc_names_files(extension: Text) -> bool {
    // SAFETY: guaranteed by the caller
    disc_files::names_files(unsafe { extension.get() })
}

/// Gives the path of each file that a game names to `add`, in alphabetical order.
///
/// # Safety
/// The texts are valid, and `add` takes `out`.
#[no_mangle]
pub unsafe extern "C" fn es_disc_files(game: Text, contents: Text, out: *mut c_void, add: Append) {
    // SAFETY: guaranteed by the caller
    let (game, contents, mut add) = unsafe { (game.get(), contents.get(), sink(out, add)) };
    disc_files::paths(game, contents)
        .iter()
        .for_each(|path| add(path));
}

/// `EsDiscGame`
#[repr(C)]
pub struct DiscGame {
    path: Text,
    root: Text,
    home: Text,
    memory: Text,
    use_cache: bool,
}

/// Gives the files of a game to `add`. True if they were read again: `memory` receives what to remember of them.
///
/// # Safety
/// The texts are valid, `add` takes `files` and `append` takes `memory`.
#[no_mangle]
pub unsafe extern "C" fn es_discs_look(
    game: &DiscGame,
    files: *mut c_void,
    add: Append,
    memory: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let discs = unsafe {
        let cache = game.use_cache.then(crate::disk::cache);
        let (root, home) = (game.root.get(), game.home.get());
        disc_files::look(game.path.get(), root, home, game.memory.get(), cache)
    };
    // SAFETY: guaranteed by the caller
    let (mut add, mut append) = unsafe { (sink(files, add), sink(memory, append)) };
    discs.files.iter().for_each(|path| add(path));
    discs.memory.map(|text| append(&text)).is_some()
}
