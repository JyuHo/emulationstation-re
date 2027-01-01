//! The remaining rules of the interface settings and of the save of the metadata page. C++ keeps the settings, the
//! files, the games and the dialog; this module converts their pointers.

use crate::metadata::Host as MetadataHost;
use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_utils::genre::Genres;
use es_utils::ui_theme_meta::{self, MetadataRow};
use std::ffi::c_void;

/// Gives the themes in their order, without regard to case.
///
/// # Safety
/// The texts are valid during the call, and `add` accepts `out` and copies the text before it returns.
#[no_mangle]
pub unsafe extern "C" fn es_ui_theme_sort(
    names: Texts,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, name: Text),
) {
    // SAFETY: guaranteed by the caller
    let names = unsafe { names.get() };
    for place in ui_theme_meta::theme_order(&names) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, names[place].into()) };
    }
}

/// Empties the settings of the old theme and of its subsets, then resets the view of each system.
///
/// # Safety
/// The setting texts are valid, and the callbacks accept `context` and only use what they receive during the call.
#[no_mangle]
pub unsafe extern "C" fn es_ui_theme_change_reset(
    settings: Texts,
    system_count: usize,
    context: *mut c_void,
    empty: unsafe extern "C" fn(context: *mut c_void, name: Text),
    reset_view: unsafe extern "C" fn(context: *mut c_void, index: usize),
) {
    // SAFETY: guaranteed by the caller
    let settings = unsafe { settings.get() };
    ui_theme_meta::reset_theme_change(
        &settings,
        system_count,
        |name| {
            // SAFETY: guaranteed by the caller
            unsafe { empty(context, name.into()) };
        },
        |index| {
            // SAFETY: guaranteed by the caller
            unsafe { reset_view(context, index) };
        },
    );
}

/// Empties the subsets of the theme of a system when its view changed. True when it changed.
///
/// # Safety
/// The texts are valid, and `empty` accepts `context` and only uses what it receives during the call.
#[no_mangle]
pub unsafe extern "C" fn es_ui_gamelist_clear_subsets(
    current_mode: Text,
    selected_mode: Text,
    theme_folder: Text,
    settings: Texts,
    context: *mut c_void,
    empty: unsafe extern "C" fn(context: *mut c_void, name: Text),
) -> bool {
    // SAFETY: guaranteed by the caller
    let (current_mode, selected_mode, theme_folder, settings) = unsafe {
        (
            current_mode.get(),
            selected_mode.get(),
            theme_folder.get(),
            settings.get(),
        )
    };
    ui_theme_meta::clear_subsets(
        current_mode,
        selected_mode,
        theme_folder,
        &settings,
        |name| {
            // SAFETY: guaranteed by the caller
            unsafe { empty(context, name.into()) };
        },
    )
}

#[repr(C)]
pub struct Row {
    id: usize,
    shown: Text,
    stored: Text,
    resolved: Text,
}

/// # Safety
/// `rows` points to `count` valid rows whose texts live for `'a`, or is null and `count` is 0.
unsafe fn collect_rows<'a>(rows: *const Row, count: usize) -> Vec<MetadataRow<'a>> {
    let rows = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(rows, count) }
    };
    rows.iter()
        .map(|row| {
            // SAFETY: guaranteed by the caller: the texts live for `'a`
            let (shown, stored, resolved) =
                unsafe { (row.shown.get(), row.stored.get(), row.resolved.get()) };
            MetadataRow {
                id: row.id,
                shown,
                stored,
                resolved,
            }
        })
        .collect()
}

/// Gives the linked files outside the folder of the gamelist that the game does not have yet.
///
/// # Safety
/// `rows` points to `count` valid rows, the texts and the host are valid during the call, and `add` accepts `out`
/// and copies the text before it returns.
#[no_mangle]
pub unsafe extern "C" fn es_ui_metadata_outside_files(
    rows: *const Row,
    count: usize,
    root: Text,
    host: &MetadataHost,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, value: Text),
) {
    // SAFETY: guaranteed by the caller
    let rows = unsafe { collect_rows(rows, count) };
    // SAFETY: guaranteed by the caller
    let root = unsafe { root.get() };
    for value in ui_theme_meta::outside_files(&rows, root, host) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, value.as_slice().into()) };
    }
}

/// Writes the changed rows. `copy` returns the copied path, or the original one if it cannot copy it.
///
/// # Safety
/// `rows` points to `count` valid rows, the texts, host and genres are valid during the call, and the callbacks
/// accept `context` and only use what they receive during the call.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_ui_metadata_keep(
    rows: *const Row,
    count: usize,
    root: Text,
    files_to_copy: Texts,
    host: &MetadataHost,
    genres: Option<&Genres>,
    context: *mut c_void,
    set: unsafe extern "C" fn(context: *mut c_void, id: usize, value: Text),
    copy: unsafe extern "C" fn(
        context: *mut c_void,
        id: usize,
        path: Text,
        root: Text,
        out: *mut c_void,
        append: Append,
    ),
) {
    // SAFETY: guaranteed by the caller
    let rows = unsafe { collect_rows(rows, count) };
    // SAFETY: guaranteed by the caller
    let (root, files) = unsafe { (root.get(), files_to_copy.get()) };
    ui_theme_meta::keep(
        &rows,
        root,
        &files,
        host,
        genres,
        |id, value| {
            // SAFETY: guaranteed by the caller
            unsafe { set(context, id as usize, value.into()) };
        },
        |id, path, root| {
            let mut copied = Vec::new();
            // SAFETY: guaranteed by the caller
            unsafe {
                copy(
                    context,
                    id as usize,
                    path.into(),
                    root.into(),
                    (&raw mut copied).cast(),
                    append_to_vec,
                )
            };
            copied
        },
    );
}

/// Gives the English names of the genres of a comma list of ids, or nothing without the loaded genres.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ui_genre_from_ids(
    genres: Option<&Genres>,
    ids: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (ids, mut out) = unsafe { (ids.get(), sink(out, append)) };
    out(&ui_theme_meta::genre_from_ids(genres, ids));
}
