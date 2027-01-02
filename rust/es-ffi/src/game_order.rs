//! The order of the games in the lists.

use crate::list::List;
use crate::text::{Text, Texts};
use es_utils::game_fields::Fields;
use es_utils::game_order::{order, Item, Rules};

/// `EsSortedGame` of `es_rust.h`.
#[repr(C)]
pub struct Game {
    fields: *const Fields,
    name: Text,
    system: Text,
    created: Text,
    is_folder: bool,
    is_favorite: bool,
    score: i32,
}

/// `EsSortRules` of `es_rust.h`.
#[repr(C)]
pub struct SortRules {
    favorites_first: bool,
    folders_first: bool,
    by_score: bool,
    articles: Texts,
}

/// Writes the places of the games once they are sorted.
///
/// # Safety
/// The games, their fields and the texts are valid, and `places` has room for as many numbers as there are games.
#[no_mangle]
pub unsafe extern "C" fn es_game_order(
    games: List<Game>,
    sort: usize,
    rules: &SortRules,
    places: *mut u32,
) {
    // SAFETY: guaranteed by the caller
    let (games, articles) = unsafe { (games.get(), rules.articles.get()) };
    // SAFETY: guaranteed by the caller
    let fields = games.iter().map(|game| unsafe { &*game.fields }.now());
    let fields: Vec<_> = fields.collect();
    let items = games.iter().zip(&fields).map(|(game, fields)| {
        // SAFETY: guaranteed by the caller
        unsafe {
            Item {
                fields,
                name: game.name.get(),
                system: game.system.get(),
                created: game.created.get(),
                is_folder: game.is_folder,
                is_favorite: game.is_favorite,
                score: game.score,
            }
        }
    });
    let rules = Rules {
        favorites_first: rules.favorites_first,
        folders_first: rules.folders_first,
        by_score: rules.by_score,
        articles: &articles,
    };
    let sorted = order(&items.collect::<Vec<_>>(), sort, &rules);
    // SAFETY: guaranteed by the caller
    unsafe { std::ptr::copy_nonoverlapping(sorted.as_ptr(), places, sorted.len()) };
}
