//! The collections of games.

use crate::list::List;
use crate::text::{sink, Append, Text, Texts};
use es_utils::collections::{
    arcade_declaration, description, games, games_list, genre_decl, genre_declaration, genre_name,
    has, is_enabled, is_favorites, kept_games, name_of_file, new_name, toggled_favorite, Kind,
    Summary, LAST_PLAYED_MAX, SUMMARY_COUNT,
};
use es_utils::game_fields::Fields;
use es_utils::game_filters::Trait;
use es_utils::genre::Genres;
use std::ffi::c_void;

/// Whether an automatic collection, whose number is a `CollectionSystemType`, has a game.
///
/// # Safety
/// The text is valid, and `has_trait` accepts `game`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_has(
    kind: i32,
    arcade_system: Text,
    fields: &Fields,
    is_arcade: bool,
    genres: Option<&Genres>,
    game: *const c_void,
    has_trait: unsafe extern "C" fn(game: *const c_void, what: Trait) -> bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let arcade_system = unsafe { arcade_system.get() };
    let kind = Kind::from_number(kind);
    has(
        kind,
        arcade_system,
        &fields.now(),
        is_arcade,
        genres,
        |what| {
            // SAFETY: guaranteed by the caller
            unsafe { has_trait(game, what) }
        },
    )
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
    games: List<*const Fields>,
    none: Text,
    various: Text,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, summary: &SummaryData),
) {
    // SAFETY: guaranteed by the caller
    let (games, none, various) = unsafe { (games.get(), none.get(), various.get()) };
    let games = games.iter().take(SUMMARY_COUNT).map(|game| {
        // SAFETY: guaranteed by the caller
        unsafe { &**game }.now()
    });
    let games: Vec<_> = games.collect();
    let summary = Summary::new(games.iter().map(|game| &***game), none, various);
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

/// The new value of the favorite flag of a game after a toggle.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_collection_toggled_favorite(current: Text) -> bool {
    // SAFETY: guaranteed by the caller
    toggled_favorite(unsafe { current.get() })
}

/// Whether a collection is the favorites one.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_collection_is_favorites(name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    is_favorites(unsafe { name.get() })
}

/// The names of the first games of a collection, one per line.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_games_list(names: Texts, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let text = games_list(&unsafe { names.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) }
}

/// Whether a genre can have its own automatic collection.
#[no_mangle]
pub extern "C" fn es_collection_genre_decl(parent_id: i32, genre_id: i32) -> bool {
    genre_decl(parent_id, genre_id)
}

/// The largest number of games of the last played collection.
#[no_mangle]
pub extern "C" fn es_collection_last_played_max() -> i32 {
    LAST_PLAYED_MAX
}

/// The number of games to keep when a collection is limited.
#[no_mangle]
pub extern "C" fn es_collection_kept_games(size: usize, limit: i32) -> usize {
    kept_games(size, limit)
}

/// The type, name and theme folder of a collection.
#[repr(C)]
pub struct DeclarationData {
    kind: i32,
    name: Text,
    theme_folder: Text,
}

/// Gives the declaration of the collection of a genre.
///
/// # Safety
/// The text is valid, and `set` accepts `out` and copies the texts.
#[no_mangle]
pub unsafe extern "C" fn es_collection_genre_declaration(
    genre_id: i32,
    short_name: Text,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, decl: &DeclarationData),
) {
    // SAFETY: guaranteed by the caller
    let short_name = unsafe { short_name.get() };
    let decl = genre_declaration(genre_id, short_name);
    let data = DeclarationData {
        kind: decl.kind,
        name: decl.name.as_slice().into(),
        theme_folder: decl.theme_folder.as_slice().into(),
    };
    // SAFETY: guaranteed by the caller
    unsafe { set(out, &data) }
}

/// Gives the declaration of the collection of an arcade system.
///
/// # Safety
/// The text is valid, and `set` accepts `out` and copies the texts.
#[no_mangle]
pub unsafe extern "C" fn es_collection_arcade_declaration(
    arcade_number: u16,
    short_name: Text,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, decl: &DeclarationData),
) {
    // SAFETY: guaranteed by the caller
    let short_name = unsafe { short_name.get() };
    let decl = arcade_declaration(arcade_number, short_name);
    let data = DeclarationData {
        kind: decl.kind,
        name: decl.name.as_slice().into(),
        theme_folder: decl.theme_folder.as_slice().into(),
    };
    // SAFETY: guaranteed by the caller
    unsafe { set(out, &data) }
}

/// The description of a non-empty collection, with the template that ngettext chose.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_description(
    template: Text,
    count: i32,
    games_list: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (template, games_list) = unsafe { (template.get(), games_list.get()) };
    let text = description(template, count, games_list);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) }
}

/// The number of games of a summary.
#[no_mangle]
pub extern "C" fn es_collection_summary_count() -> usize {
    SUMMARY_COUNT
}
