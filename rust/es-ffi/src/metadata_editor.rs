//! The page that changes what ES knows about a game or a folder.

use crate::metadata::Host;
use crate::text::{sink, Append, Text};
use es_utils::metadata;
use es_utils::metadata_editor::{self as editor, Editor};
use std::ffi::c_void;

/// Gives the rows of the page: the number of a field, and how it is changed.
///
/// # Safety
/// `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_rows(
    is_folder: bool,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, id: u8, editor: Editor),
) {
    for (id, editor) in editor::rows(is_folder) {
        // SAFETY: guaranteed by the caller
        unsafe { add(context, id as u8, editor) };
    }
}

/// If the page takes what a scraper found.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_takes(id: usize, found: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let found = unsafe { found.get() };
    metadata::from_number(id).is_some_and(|field| editor::takes(field, found))
}

/// Gives what the game keeps of a value of the page.
///
/// # Safety
/// The text and the host are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_kept(
    id: usize,
    shown: Text,
    host: &Host,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (shown, mut out) = unsafe { (shown.get(), sink(out, append)) };
    if let Some(field) = metadata::from_number(id) {
        out(editor::kept(field, shown, host));
    }
}

/// If the user changed a value.
///
/// # Safety
/// The texts and the host are valid.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_is_changed(
    id: usize,
    stored: Text,
    shown: Text,
    host: &Host,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (stored, shown) = unsafe { (stored.get(), shown.get()) };
    let field = metadata::from_number(id);
    field.is_some_and(|field| editor::is_changed(field, stored, shown, host))
}

/// The buttons of the page, as a mask: 1 save, 2 scrape, 4 delete, 8 cancel.
#[no_mangle]
pub extern "C" fn es_metadata_buttons(ignore_platform: bool, can_delete: bool) -> u8 {
    editor::buttons(ignore_platform, can_delete)
        .into_iter()
        .fold(0, |mask, button| {
            mask | match button {
                editor::Button::Save => 1,
                editor::Button::Scrape => 2,
                editor::Button::Delete => 4,
                editor::Button::Cancel => 8,
            }
        })
}

/// The kind of file browser that a path row opens. The numbers are those of `EsMetadataFileBrowser`.
#[repr(u8)]
pub enum FileBrowser {
    Video,
    Document,
    Images,
    Files,
}

/// The path shown under the title of the page.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_subtitle(
    game_path: Text,
    root: Text,
    home: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (game_path, root, home, mut out) =
        unsafe { (game_path.get(), root.get(), home.get(), sink(out, append)) };
    out(&editor::subtitle(game_path, root, home));
}

/// The kind of file browser that a path row opens.
///
/// # Safety
/// No pointer is used.
#[no_mangle]
pub extern "C" fn es_metadata_file_browser(
    editor_kind: Editor,
    has_parent_extensions: bool,
) -> FileBrowser {
    match editor::file_browser_kind(editor_kind, has_parent_extensions) {
        editor::FileBrowserKind::Video => FileBrowser::Video,
        editor::FileBrowserKind::Document => FileBrowser::Document,
        editor::FileBrowserKind::Images => FileBrowser::Images,
        editor::FileBrowserKind::Files => FileBrowser::Files,
    }
}
