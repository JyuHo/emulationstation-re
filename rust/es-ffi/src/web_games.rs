//! What the web API tells and receives about the games.

use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_utils::web_games::{self, media, read, Game, Games, System as WebSystem};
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

/// `EsWebSystem` of `es_rust_web_games.h`.
#[repr(C)]
pub struct WebSystemData {
    name: Text,
    full_name: Text,
    hardware_type: Text,
    manufacturer: Text,
    release_year: i32,
    theme: Text,
    extensions: Texts,
    visible: bool,
    group: Text,
    collection: bool,
    game_system: bool,
    group_system: bool,
    total_games: i32,
    visible_games: i32,
    favorite_games: i32,
    played_games: i32,
    hidden_games: i32,
    most_played_game: Text,
    has_logo: bool,
    logo: Text,
}

/// # Safety
/// The texts are valid.
unsafe fn system(data: &WebSystemData) -> WebSystem<'_> {
    // SAFETY: guaranteed by the caller
    unsafe {
        WebSystem {
            name: data.name.get(),
            full_name: data.full_name.get(),
            hardware_type: data.hardware_type.get(),
            manufacturer: data.manufacturer.get(),
            release_year: data.release_year,
            theme: data.theme.get(),
            extensions: data.extensions.get(),
            visible: data.visible,
            group: data.group.get(),
            collection: data.collection,
            game_system: data.game_system,
            group_system: data.group_system,
            total_games: data.total_games,
            visible_games: data.visible_games,
            favorite_games: data.favorite_games,
            played_games: data.played_games,
            hidden_games: data.hidden_games,
            most_played_game: data.most_played_game.get(),
            logo: data.has_logo.then(|| data.logo.get()),
        }
    }
}

/// Gives one system as the web API describes it.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_web_system_json(
    data: &WebSystemData,
    localpaths: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let system = unsafe { system(data) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&web_games::system_json(&system, localpaths)) }
}

/// Gives the list of systems as the web API describes it.
///
/// # Safety
/// The list and its texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_web_system_list_json(
    data: *const WebSystemData,
    count: usize,
    localpaths: bool,
    out: *mut c_void,
    append: Append,
) {
    let list = if count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(data, count) }
    };
    let systems: Vec<WebSystem> = list
        .iter()
        // SAFETY: guaranteed by the caller
        .map(|data| unsafe { system(data) })
        .collect();
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&web_games::system_list_json(&systems, localpaths)) }
}
