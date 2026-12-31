//! What the lists of a folder show or hide.

use crate::text::Text;
use es_utils::folder_view::{self, Filter};

/// The filter of a recursive walk. Closed with `es_folder_filter_close`.
#[allow(dead_code)]
pub struct FolderFilter(Filter);

/// # Safety
/// The text is valid.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_folder_filter_recursive(
    global_show_hidden: bool,
    scoped_show_hidden: Text,
    is_kiosk: bool,
    is_kid: bool,
    wants_only_games: bool,
    is_game_system: bool,
    is_collection: bool,
    hidden_extensions: Text,
) -> *mut FolderFilter {
    // SAFETY: guaranteed by the caller
    let filter = unsafe {
        Filter::recursive(
            global_show_hidden,
            scoped_show_hidden.get(),
            is_kiosk,
            is_kid,
            wants_only_games,
            is_game_system,
            is_collection,
            hidden_extensions.get(),
        )
    };
    Box::into_raw(Box::new(FolderFilter(filter)))
}

/// # Safety
/// The text is valid.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_folder_filter_view(
    global_show_hidden: bool,
    scoped_show_hidden: Text,
    force_disable_filters: bool,
    is_kiosk: bool,
    is_kid: bool,
    is_game_system: bool,
    is_collection: bool,
    hidden_extensions: Text,
) -> *mut FolderFilter {
    // SAFETY: guaranteed by the caller
    let filter = unsafe {
        Filter::for_view(
            global_show_hidden,
            scoped_show_hidden.get(),
            force_disable_filters,
            is_kiosk,
            is_kid,
            is_game_system,
            is_collection,
            hidden_extensions.get(),
        )
    };
    Box::into_raw(Box::new(FolderFilter(filter)))
}

/// # Safety
/// `filter` comes from one of the constructors and is not used afterwards.
#[no_mangle]
pub unsafe extern "C" fn es_folder_filter_close(filter: Option<Box<FolderFilter>>) {
    drop(filter);
}

/// # Safety
/// The filter and the text are valid.
#[no_mangle]
pub unsafe extern "C" fn es_folder_filter_hides_recursive(
    filter: &FolderFilter,
    hidden: bool,
    kid_game: bool,
    file_name: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let file_name = unsafe { file_name.get() };
    filter.0.hides_recursive(hidden, kid_game, file_name)
}

/// # Safety
/// The filter and the text are valid.
#[no_mangle]
pub unsafe extern "C" fn es_folder_filter_hides_view(
    filter: &FolderFilter,
    hidden: bool,
    kid_game: bool,
    is_game: bool,
    file_name: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let file_name = unsafe { file_name.get() };
    filter.0.hides_view(hidden, kid_game, is_game, file_name)
}

/// Whether the hidden files of a folder are shown when a list is read recursively.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_folder_show_hidden(global: bool, scoped: Text, is_kiosk: bool) -> bool {
    // SAFETY: guaranteed by the caller
    let scoped = unsafe { scoped.get() };
    folder_view::show_hidden(global, scoped, is_kiosk)
}

/// Whether a folder with these hidden games shows one game, and which. -1 if none.
///
/// # Safety
/// `hidden` points to `count` booleans.
#[no_mangle]
pub unsafe extern "C" fn es_folder_unique_game(
    hidden: *const bool,
    count: usize,
    show_hidden: bool,
) -> i32 {
    let hidden = if count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(hidden, count) }
    };
    folder_view::unique_game(hidden, show_hidden)
        .and_then(|place| i32::try_from(place).ok())
        .unwrap_or(-1)
}
