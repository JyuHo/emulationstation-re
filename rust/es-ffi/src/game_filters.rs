//! The filters of the lists of games. A filter is a `FilterIndexType`: nothing happens with an unknown number.

use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_utils::game_fields::Fields;
use es_utils::game_filters::{from_number, Filters, Game, Host, Trait, FILTERS};
use es_utils::genre::Genres;
use es_utils::xml_tree::Tree;
use std::ffi::c_void;

/// `EsFilteredGame` of `es_rust.h`.
#[repr(C)]
pub struct FilteredGame {
    fields: *const Fields,
    name: Text,
    system: Text,
    is_game: bool,
    game: *const c_void,
    has: unsafe extern "C" fn(game: *const c_void, what: Trait) -> bool,
    has_media: unsafe extern "C" fn(game: *const c_void, key: Text) -> bool,
}

// SAFETY of the calls: the functions accept the game, and only use the text before they return
impl Host for FilteredGame {
    fn has(&self, what: Trait) -> bool {
        // SAFETY: see above
        unsafe { (self.has)(self.game, what) }
    }

    fn has_media(&self, key: &[u8]) -> bool {
        // SAFETY: see above
        unsafe { (self.has_media)(self.game, key.into()) }
    }
}

#[no_mangle]
pub extern "C" fn es_filters_new() -> *mut Filters {
    Box::into_raw(Box::default())
}

/// # Safety
/// `filters` comes from `es_filters_new` and is not used afterwards. Null does nothing.
#[no_mangle]
pub unsafe extern "C" fn es_filters_close(filters: *mut Filters) {
    if filters.is_null() {
        return;
    }
    // SAFETY: guaranteed by the caller
    drop(unsafe { Box::from_raw(filters) });
}

/// The number of the filter at this place in the menu. False after the last one.
///
/// # Safety
/// `number` can be written.
#[no_mangle]
pub unsafe extern "C" fn es_filter_at(index: usize, number: *mut i32) -> bool {
    let Some(filter) = FILTERS.get(index) else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    unsafe { number.write(filter.1) };
    true
}

/// Gives the values that the user can choose, or only those that are chosen.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_filters_values(
    filters: &Filters,
    filter: i32,
    only_chosen: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let give = unsafe { sink(out, append) };
    match from_number(filter) {
        Some(filter) if only_chosen => filters.chosen(filter).for_each(give),
        Some(filter) => filters.known(filter).for_each(give),
        None => {}
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_filters_is_chosen(filters: &Filters, filter: i32, value: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let value = unsafe { value.get() };
    from_number(filter).is_some_and(|filter| filters.is_chosen(filter, value))
}

#[no_mangle]
pub extern "C" fn es_filters_is_active(filters: &Filters, filter: i32) -> bool {
    from_number(filter).is_some_and(|filter| filters.is_active(filter))
}

/// The filter is active if there are values, even unknown ones.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_filters_choose(filters: &mut Filters, filter: i32, values: Texts) {
    // SAFETY: guaranteed by the caller
    let values = unsafe { values.get() };
    if let Some(filter) = from_number(filter) {
        filters.choose(filter, &values);
        filters.set_active(filter, !values.is_empty());
    }
}

/// Valid until the text is changed.
#[no_mangle]
pub extern "C" fn es_filters_text(filters: &Filters) -> Text {
    filters.text().into()
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_filters_set_text(
    filters: &mut Filters,
    text: Text,
    by_relevance: bool,
) {
    // SAFETY: guaranteed by the caller
    filters.set_text(unsafe { text.get() }, by_relevance);
}

#[no_mangle]
pub extern "C" fn es_filters_is_by_relevance(filters: &Filters) -> bool {
    filters.is_by_relevance()
}

#[no_mangle]
pub extern "C" fn es_filters_is_filtered(filters: &Filters) -> bool {
    filters.is_filtered()
}

/// The known values and the systems stay.
#[no_mangle]
pub extern "C" fn es_filters_clear(filters: &mut Filters) {
    filters.clear();
}

/// Forgets the games too.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_filters_reset(filters: &mut Filters, tags: Texts, has_downloads: bool) {
    // SAFETY: guaranteed by the caller
    filters.reset(&unsafe { tags.get() }, has_downloads);
}

/// Adds the known values of others.
#[no_mangle]
pub extern "C" fn es_filters_import(filters: &mut Filters, other: &Filters) {
    filters.import(other);
}

/// Takes everything but the systems.
#[no_mangle]
pub extern "C" fn es_filters_copy(filters: &mut Filters, other: &Filters) {
    filters.copy(other);
}

/// True for all the systems if none is chosen.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_filters_has_system(filters: &Filters, system: Text) -> bool {
    // SAFETY: guaranteed by the caller
    filters.has_system(unsafe { system.get() })
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_filters_choose_system(
    filters: &mut Filters,
    system: Text,
    is_chosen: bool,
) {
    // SAFETY: guaranteed by the caller
    filters.choose_system(unsafe { system.get() }, is_chosen);
}

#[no_mangle]
pub extern "C" fn es_filters_clear_systems(filters: &mut Filters) {
    filters.clear_systems();
}

/// Adds the values of a game to the known ones, or takes them out.
#[no_mangle]
pub extern "C" fn es_filters_index(
    filters: &mut Filters,
    game: &Fields,
    genres: Option<&Genres>,
    is_removed: bool,
) {
    filters.index(&game.now(), genres, is_removed);
}

/// 0 if the game is hidden. With a search, the smallest is the best.
///
/// # Safety
/// The game is valid.
#[no_mangle]
pub unsafe extern "C" fn es_filters_score(
    filters: &Filters,
    game: &FilteredGame,
    genres: Option<&Genres>,
    has_pinyin: bool,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let (fields, name, system) =
        unsafe { ((*game.fields).now(), game.name.get(), game.system.get()) };
    let game = Game {
        fields: &fields,
        name,
        system,
        is_game: game.is_game,
        host: game,
    };
    filters.score(&game, genres, has_pinyin)
}

/// Reads the element of a dynamic collection. `node` is in the document.
#[no_mangle]
pub extern "C" fn es_filters_load(
    filters: &mut Filters,
    tree: &Tree,
    node: u32,
    genres: Option<&Genres>,
) {
    filters.load(tree, node, genres);
}

/// `genre_name` gives the name of a genre from its number.
///
/// # Safety
/// `node` is in the document, and `genre_name` accepts any text.
#[no_mangle]
pub unsafe extern "C" fn es_filters_save(
    filters: &Filters,
    tree: &mut Tree,
    node: u32,
    genre_name: unsafe extern "C" fn(id: Text, out: *mut c_void, append: Append),
) {
    filters.save(tree, node, |id| {
        let mut name: Vec<u8> = Vec::new();
        // SAFETY: guaranteed by the caller
        unsafe { genre_name(id.into(), (&raw mut name).cast(), append_to_vec) };
        name
    });
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn null_is_ignored() {
        // SAFETY: null is accepted
        unsafe { es_filters_close(std::ptr::null_mut()) };
    }
}
