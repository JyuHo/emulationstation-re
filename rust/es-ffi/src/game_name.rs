//! The names of the games in the lists, and the jumps by letter.

use crate::text::{sink, Append, Text, Texts};
use es_utils::game_name::{self, Game, Side};
use es_utils::letters;
use es_utils::metadata::Metadata;
use std::ffi::c_void;

/// `EsShownGame` of `es_rust.h`.
#[repr(C)]
pub struct ShownGame {
    name: Text,
    fields: *const Metadata,
    source: *const Metadata,
    system: Text,
    flag: Text,
    tags: Texts,
    icons: u32,
    /// 1 before the name, 2 after it.
    flag_side: i32,
    /// 0 before the name, 1 after it.
    tag_side: i32,
    has_system: bool,
    has_versions: bool,
    is_favorite: bool,
    is_folder: bool,
    has_folder_icon: bool,
}

/// Gives the name of a game in a list with this sort.
///
/// # Safety
/// The texts and the fields are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_shown_name(
    game: &ShownGame,
    sort: usize,
    unknown: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (tags, unknown, mut out) = unsafe { (game.tags.get(), unknown.get(), sink(out, append)) };
    // SAFETY: guaranteed by the caller
    let game = unsafe {
        Game {
            name: game.name.get(),
            fields: &*game.fields,
            source: &*game.source,
            system: game.has_system.then(|| game.system.get()),
            flag: game.flag.get(),
            flag_side: match game.flag_side {
                1 => Side::Before,
                2 => Side::After,
                _ => Side::Hidden,
            },
            tags: &tags,
            tag_side: match game.tag_side {
                0 => Side::Before,
                1 => Side::After,
                _ => Side::Hidden,
            },
            icons: game.icons,
            has_versions: game.has_versions,
            is_favorite: game.is_favorite,
            is_folder: game.is_folder,
            has_folder_icon: game.has_folder_icon,
        }
    };
    out(&game_name::shown(&game, sort, unknown));
}

/// Gives the icon of a flag, or nothing if there is none.
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_flag_icon(language: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (language, mut out) = unsafe { (language.get(), sink(out, append)) };
    out(game_name::flag(language).as_bytes());
}

/// Gives the first letters of the names, sorted.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_letters(names: Texts, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (names, mut out) = unsafe { (names.get(), sink(out, append)) };
    for letter in letters::letters(&names) {
        out(&letter);
    }
}

/// The first name with this letter, or -1.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_letters_find(names: Texts, letter: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    let (names, letter) = unsafe { (names.get(), letter.get()) };
    letters::find(&names, letter).map_or(-1, |name| name as i32)
}

/// The letter some places after the one of a name, or -1.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_letters_after(letters: Texts, name: Text, by: i32) -> i32 {
    // SAFETY: guaranteed by the caller
    let (letters, name) = unsafe { (letters.get(), name.get()) };
    letters::after(&letters, name, by).map_or(-1, |letter| letter as i32)
}
