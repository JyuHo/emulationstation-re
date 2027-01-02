//! The versions of the games.

use crate::game_tree::{give_all, values, Give};
use crate::library::{games, library, Host};
use crate::list::List;
use crate::text::{sink, Append, ByValue};
use es_utils::game_tree::Id;
use es_utils::library::Value;
use std::ffi::c_void;

/// `EsVersion`: a game that goes with another one
#[allow(dead_code)] // C++ gives them
#[repr(u8)]
pub enum Version {
    /// Zero if it has none
    Parent,
    /// The parent whose medias can stand for the missing ones, or zero
    MediaParent,
    /// The parent, or the game itself
    GroupParent,
    /// The version that starts, or the game itself
    Default,
}

#[no_mangle]
pub extern "C" fn es_game_version(host: &Host, game: Id, ByValue(what): ByValue<Version>) -> Value {
    let games = games(host);
    let found = match what {
        Version::Parent => games.parent_game(game),
        Version::MediaParent => games.media_parent(game),
        Version::GroupParent => Some(games.group_parent(game)),
        Version::Default => Some(games.default_version(game)),
    };
    found.and_then(|id| library().value(id)).unwrap_or_default()
}

/// `EsVersions`: games that go with another one
#[allow(dead_code)] // C++ gives them
#[repr(u8)]
pub enum Versions {
    /// Those that have it as their parent
    Children,
    /// The parent and its children. The first one is the one that starts
    Group,
}

/// # Safety
/// `give` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_versions(
    host: &Host,
    game: Id,
    ByValue(what): ByValue<Versions>,
    out: *mut c_void,
    give: Give,
) {
    let games = games(host);
    let found = match what {
        Versions::Children => games.child_games(game),
        Versions::Group => games.versions_of(game),
    };
    let found = values(&library().read().tree, found);
    // SAFETY: guaranteed by the caller
    unsafe { give_all(&found, out, give) }
}

/// Whether a list shows this game for its versions
#[no_mangle]
pub extern "C" fn es_game_has_versions(host: &Host, game: Id) -> bool {
    games(host).has_versions(game)
}

/// Nothing chooses the parent.
#[no_mangle]
pub extern "C" fn es_game_choose_version(host: &Host, game: Id, version: Option<&Id>) {
    games(host).set_default_version(game, version.copied());
}

/// Whether the player chooses the version each time that the game starts
#[no_mangle]
pub extern "C" fn es_game_asks_version(host: &Host, game: Id) -> bool {
    games(host).asks_version(game)
}

/// Whether what the cursor is on stands for this game
#[no_mangle]
pub extern "C" fn es_game_is_entry_of(host: &Host, cursor: Id, game: Id) -> bool {
    games(host).is_entry_of(cursor, game)
}

/// Gives the extensions that the parent of a game can have.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_parent_extensions(
    host: &Host,
    game: Id,
    out: *mut c_void,
    append: Append,
) {
    let extensions = games(host).parent_extensions(game);
    // SAFETY: guaranteed by the caller
    let out = unsafe { sink(out, append) };
    extensions.iter().map(Vec::as_slice).for_each(out);
}

/// Gives the games of a list that another version stands for: those of the systems, not of the collections.
///
/// # Safety
/// The list is valid, and `give` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_hidden_versions(
    host: &Host,
    items: List<Id>,
    is_collection: bool,
    out: *mut c_void,
    give: Give,
) {
    // SAFETY: guaranteed by the caller
    let hidden = games(host).hidden_versions(unsafe { items.get() }, is_collection);
    let hidden = values(&library().read().tree, hidden);
    // SAFETY: guaranteed by the caller
    unsafe { give_all(&hidden, out, give) }
}
