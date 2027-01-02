//! The pictures and the videos of the games.

use crate::library::{games, Host};
use crate::text::{sink, Append, ByValue};
use es_utils::game_media_paths::Media;
use es_utils::game_tree::Id;
use std::ffi::c_void;

/// Gives the path of a media. It is empty if the game has none.
///
/// # Safety
/// The functions of the host are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_media(
    host: &Host,
    game: Id,
    ByValue(media): ByValue<Media>,
    out: *mut c_void,
    append: Append,
) {
    let path = games(host).media(game, media);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

#[no_mangle]
pub extern "C" fn es_game_has_medias(host: &Host, game: Id) -> bool {
    games(host).has_medias(game)
}

/// Gives each picture of the fields of a game.
///
/// # Safety
/// The functions of the host are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_field_pictures(
    host: &Host,
    game: Id,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let give = unsafe { sink(out, add) };
    let pictures = games(host).pictures(game);
    pictures.iter().map(Vec::as_slice).for_each(give);
}
