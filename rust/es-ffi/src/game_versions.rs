//! The versions of a game, that the lists show as one game.

use crate::list::List;
use crate::text::{Text, Texts};
use es_utils::game_versions::{hidden, parents, Game, Listed};

/// `EsVersion` of `es_rust.h`.
#[repr(C)]
pub struct Version {
    path: Text,
    parent: Text,
    clone_of: Text,
    folder: Text,
    extensions: Texts,
}

/// Writes the place of the parent of each game, or -1.
///
/// # Safety
/// The games and their texts are valid, and `places` has room for as many numbers as there are games.
#[no_mangle]
pub unsafe extern "C" fn es_versions_parents(games: List<Version>, places: *mut i64) {
    // SAFETY: guaranteed by the caller
    let games = unsafe { games.get() }.iter().map(|game| unsafe {
        Game {
            path: game.path.get(),
            parent: game.parent.get(),
            clone_of: game.clone_of.get(),
            folder: game.folder.get(),
            extensions: game.extensions.get(),
        }
    });
    let found = parents(&games.collect::<Vec<_>>());
    for (at, parent) in found.into_iter().enumerate() {
        let parent = parent.and_then(|parent| i64::try_from(parent).ok());
        // SAFETY: guaranteed by the caller
        unsafe { places.add(at).write(parent.unwrap_or(-1)) }
    }
}

/// Writes whether each game of a list is hidden, since another one stands for its group.
///
/// # Safety
/// The games are valid, and `are_hidden` has room for as many answers as there are games.
#[no_mangle]
pub unsafe extern "C" fn es_versions_hidden(
    list: List<Listed>,
    is_collection: bool,
    are_hidden: *mut bool,
) {
    // SAFETY: guaranteed by the caller
    let found = hidden(unsafe { list.get() }, is_collection);
    // SAFETY: guaranteed by the caller
    unsafe { std::ptr::copy_nonoverlapping(found.as_ptr(), are_hidden, found.len()) };
}
