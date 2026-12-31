//! The collections of games.

use crate::list::List;
use crate::text::{sink, Append, Text, Texts};
use es_utils::collections::{
    collections_folder, custom_collection_config_path, filtered_collection_path, games, genre_name,
    has, is_enabled, name_of_file, new_name, Kind, Summary, SUMMARY_COUNT,
};
use es_utils::game_filters::Trait;
use es_utils::genre::Genres;
use es_utils::metadata::Metadata;
use std::ffi::c_void;

/// Whether an automatic collection, whose number is a `CollectionSystemType`, has a game.
///
/// # Safety
/// The text is valid, and `has_trait` accepts `game`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_has(
    kind: i32,
    arcade_system: Text,
    fields: &Metadata,
    is_arcade: bool,
    genres: Option<&Genres>,
    game: *const c_void,
    has_trait: unsafe extern "C" fn(game: *const c_void, what: Trait) -> bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let arcade_system = unsafe { arcade_system.get() };
    let kind = Kind::from_number(kind);
    has(kind, arcade_system, fields, is_arcade, genres, |what| {
        // SAFETY: guaranteed by the caller
        unsafe { has_trait(game, what) }
    })
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_genre_name(name: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (name, mut out) = unsafe { (name.get(), sink(out, append)) };
    out(&genre_name(name));
}

/// Gives a free name, close to the wanted one.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_new_name(
    wanted: Text,
    used: Texts,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (wanted, used, mut out) = unsafe { (wanted.get(), used.get(), sink(out, append)) };
    out(&new_name(wanted, |name| used.contains(&name)));
}

/// The name of a collection of the user, a part of the one of its file. Empty if it is not one.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_collection_name_of_file(file: Text) -> Text {
    // SAFETY: guaranteed by the caller
    name_of_file(unsafe { file.get() })
        .unwrap_or_default()
        .into()
}

/// Gives each path of the content of the file of a collection.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_games(file: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (file, out) = unsafe { (file.get(), sink(out, append)) };
    games(file).for_each(out);
}

/// `EsCollectionSummary` of `es_rust.h`.
#[repr(C)]
pub struct SummaryData {
    rating: Text,
    players: Text,
    release_date: Text,
    developer: Text,
    genre: Text,
}

/// Gives to `set` what a list shows of a collection, from its first games.
///
/// # Safety
/// The games and the texts are valid, and `set` accepts `out` and copies the texts.
#[no_mangle]
pub unsafe extern "C" fn es_collection_summary(
    games: List<*const Metadata>,
    none: Text,
    various: Text,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, summary: &SummaryData),
) {
    // SAFETY: guaranteed by the caller
    let (games, none, various) = unsafe { (games.get(), none.get(), various.get()) };
    let games = games.iter().take(SUMMARY_COUNT).map(|game| {
        // SAFETY: guaranteed by the caller
        unsafe { &**game }
    });
    let summary = Summary::new(games, none, various);
    let data = SummaryData {
        rating: summary.rating[..].into(),
        players: summary.players[..].into(),
        release_date: summary.release_date[..].into(),
        developer: summary.developer[..].into(),
        genre: summary.genre[..].into(),
    };
    // SAFETY: guaranteed by the caller
    unsafe { set(out, &data) }
}

/// Gives the folder of the collections of the user.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_folder(data: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let data = unsafe { data.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&collections_folder(data)) }
}

/// Gives the file of a dynamic collection.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_filtered_path(
    data: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (data, name) = unsafe { (data.get(), name.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&filtered_collection_path(data, name)) }
}

/// Gives the file of the settings of a custom collection.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_custom_path(
    data: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (data, name) = unsafe { (data.get(), name.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&custom_collection_config_path(data, name)) }
}

/// Whether a setting lists this collection.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_collection_is_enabled(setting: Text, name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (setting, name) = unsafe { (setting.get(), name.get()) };
    is_enabled(setting, name)
}
