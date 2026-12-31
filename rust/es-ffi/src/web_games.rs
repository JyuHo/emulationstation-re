//! What the web API tells and receives about the games.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::web_games::{self, media, read, Game, Games};
use std::ffi::c_void;

/// `EsWebGame` of `es_rust_web_games.h`.
#[repr(C)]
pub struct WebGame {
    id: Text,
    path: Text,
    name: Text,
    system: Text,
    source: Text,
}

#[no_mangle]
pub extern "C" fn es_web_games_new(is_list: bool) -> *mut Games {
    Box::into_raw(Box::new(Games::new(is_list)))
}

/// # Safety
/// The texts of the game are valid, and `value` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_web_games_add(
    games: &mut Games,
    game: &WebGame,
    has_paths: bool,
    context: *const c_void,
    value: unsafe extern "C" fn(
        context: *const c_void,
        field: u8,
        out: *mut c_void,
        append: Append,
    ),
) {
    // SAFETY: guaranteed by the caller
    let game = unsafe {
        Game {
            id: game.id.get(),
            path: game.path.get(),
            name: game.name.get(),
            system: game.system.get(),
            source: game.source.get(),
        }
    };
    games.add(&game, has_paths, |field| {
        let mut out: Vec<u8> = Vec::new();
        // SAFETY: guaranteed by the caller
        unsafe { value(context, field as u8, (&raw mut out).cast(), append_to_vec) };
        out
    });
}

/// Gives the JSON text.
///
/// # Safety
/// `games` comes from `es_web_games_new` and is not used afterwards, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_web_games_finish(games: *mut Games, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&Box::from_raw(games).finish()) };
}

/// Gives the fields that a client sent.
///
/// # Safety
/// The text is valid, and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_web_game_read(
    json: Text,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, field: u8, value: Text),
) {
    // SAFETY: guaranteed by the caller
    read(unsafe { json.get() }, |field, value| unsafe {
        set(out, field as u8, value.into());
    });
}

/// Returns the field of a media that a client sent, and gives its extension. -1 if ES cannot show it there.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_web_game_media(
    key: Text,
    content_type: Text,
    out: *mut c_void,
    append: Append,
) -> i32 {
    // SAFETY: guaranteed by the caller
    match media(unsafe { key.get() }, unsafe { content_type.get() }) {
        Some((field, extension)) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(&extension) };
            field as i32
        }
        None => -1,
    }
}

/// Gives the capabilities of the web API as JSON.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_web_caps(version: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let version = unsafe { version.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&web_games::caps(version)) }
}
