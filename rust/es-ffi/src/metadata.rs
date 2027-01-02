//! The fields of the games. C++ and the library share those of a game: each one keeps a count of them.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::game_fields::Fields;
use es_utils::metadata::{self, Field, Import, COUNT, FIELDS};
use es_utils::xml_tree::Tree;
use std::ffi::c_void;
use std::sync::Arc;

/// `EsMetadataField` of `es_rust.h`.
#[repr(C)]
pub struct Described {
    id: u8,
    kind: u8,
    is_statistic: bool,
    is_for_folders: bool,
    is_attribute: bool,
    key: Text,
    default: Text,
}

impl From<&'static Field> for Described {
    fn from(field: &'static Field) -> Self {
        Self {
            id: field.id as u8,
            kind: field.kind as u8,
            is_statistic: field.is_statistic,
            is_for_folders: field.is_for_folders,
            is_attribute: field.is_attribute,
            key: field.key.as_bytes().into(),
            default: field.default.as_bytes().into(),
        }
    }
}

/// `EsMetadataHost` of `es_rust.h`.
#[repr(C)]
pub struct Host {
    home: Text,
    resolve: unsafe extern "C" fn(path: Text, folder: Text, out: *mut c_void, append: Append),
    exists: unsafe extern "C" fn(path: Text) -> bool,
    time: unsafe extern "C" fn(text: Text) -> i64,
    date: unsafe extern "C" fn(time: i64, out: *mut c_void, append: Append),
}

// SAFETY of the calls: the functions accept any text, and only use it before they return
impl metadata::Host for Host {
    fn home(&self) -> &[u8] {
        // SAFETY: the text lives as long as the host
        unsafe { self.home.get() }
    }

    fn resolve(&self, path: &[u8], folder: &[u8]) -> Vec<u8> {
        let mut out: Vec<u8> = Vec::new();
        // SAFETY: see above
        unsafe {
            (self.resolve)(
                path.into(),
                folder.into(),
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn exists(&self, path: &[u8]) -> bool {
        // SAFETY: see above
        unsafe { (self.exists)(path.into()) }
    }

    fn time(&self, text: &[u8]) -> i64 {
        // SAFETY: see above
        unsafe { (self.time)(text.into()) }
    }

    fn date(&self, time: i64) -> Vec<u8> {
        let mut out: Vec<u8> = Vec::new();
        // SAFETY: see above
        unsafe { (self.date)(time, (&raw mut out).cast(), append_to_vec) };
        out
    }
}

/// The fields in the order of the editor. False after the last one.
///
/// # Safety
/// `field` can be written.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_field(index: usize, field: *mut Described) -> bool {
    let Some(found) = FIELDS.get(index) else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    unsafe { field.write(found.into()) };
    true
}

/// The number of the field with this name, or -1.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_find(key: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    let found = metadata::find(unsafe { key.get() });
    found.map_or(-1, |field| field.id as i32)
}

/// The kind of the values of a field.
#[no_mangle]
pub extern "C" fn es_metadata_kind(id: usize) -> u8 {
    metadata::from_number(id).map_or(0, |field| field.kind as u8)
}

/// Whether the field with this number is a path to a media.
#[no_mangle]
pub extern "C" fn es_metadata_is_path(id: usize) -> bool {
    metadata::is_path(id)
}

#[no_mangle]
pub extern "C" fn es_metadata_new() -> *const Fields {
    Arc::into_raw(Arc::default())
}

/// # Safety
/// `game` comes from `es_metadata_new` and is not used afterwards. Null does nothing.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_close(game: *const Fields) {
    if game.is_null() {
        return;
    }
    // SAFETY: guaranteed by the caller
    drop(unsafe { Arc::from_raw(game) });
}

#[no_mangle]
pub extern "C" fn es_metadata_copy(game: &Fields, other: &Fields) {
    game.copy(other);
}

/// The value as it is stored: a path can be relative. With a host, it is a whole one.
///
/// # Safety
/// `append` accepts `out`. It does not use the fields.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_get(
    game: &Fields,
    id: usize,
    whole: Option<&Host>,
    out: *mut c_void,
    append: Append,
) {
    let Some(field) = metadata::from_number(id) else {
        return;
    };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    let game = game.now();
    match whole {
        Some(host) => out(&game.whole(field.id, host)),
        None => out(game.get(field.id)),
    }
}

/// False if the game already had this value.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_set(
    game: &Fields,
    id: usize,
    value: Text,
    home: Text,
) -> bool {
    let Some(field) = metadata::from_number(id) else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    unsafe { game.set(field.id, value.get(), home.get()) }
}

#[no_mangle]
pub extern "C" fn es_metadata_was_changed(game: &Fields) -> bool {
    game.now().was_changed
}

#[no_mangle]
pub extern "C" fn es_metadata_set_changed(game: &Fields, was_changed: bool) {
    game.set_changed(was_changed);
}

/// Gives the folder that the paths start from, if there is one.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_folder(game: &Fields, out: *mut c_void, append: Append) {
    if let Some(folder) = game.folder() {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(&folder) }
    }
}

/// True if the game changed of parent. The folder is the one of the system.
///
/// # Safety
/// The text and the host are valid, and `node` is in the document.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_load(
    game: &Fields,
    tree: &Tree,
    node: u32,
    folder: Text,
    checks_medias: bool,
    host: &Host,
) -> bool {
    // SAFETY: guaranteed by the caller
    let folder = unsafe { folder.get() };
    game.load((tree, node), folder, checks_medias, host)
}

/// The paths start from `folder`, or are whole.
///
/// # Safety
/// The text and the host are valid, and `node` is in the document.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_save(
    game: &Fields,
    tree: &mut Tree,
    node: u32,
    keeps_defaults: bool,
    folder: Text,
    is_whole: bool,
    host: &Host,
) {
    // SAFETY: guaranteed by the caller
    let folder = unsafe { folder.get() };
    let whole_from = game.folder().filter(|_| is_whole);
    let game = game.now();
    game.save(
        tree,
        node,
        keeps_defaults,
        folder,
        whole_from.as_deref(),
        host,
    );
}

/// `skipped` has one bit for each field that the scraper must not change.
#[no_mangle]
pub extern "C" fn es_metadata_import(
    game: &Fields,
    source: &Fields,
    names: bool,
    descriptions: bool,
    skipped: u64,
    host: &Host,
) {
    const { assert!(COUNT <= 64) };
    let import = Import {
        names,
        descriptions,
        skipped,
    };
    game.import(source, import, host);
}

/// Nothing changes for a scraper whose dates are not kept.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_set_scraped(game: &Fields, scraper: Text, time: i64) {
    // SAFETY: guaranteed by the caller
    game.set_scraped(unsafe { scraper.get() }, time);
}

/// When this scraper found the game, or 0.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_scraped(game: &Fields, scraper: Text) -> i64 {
    // SAFETY: guaranteed by the caller
    let time = game.now().scraped(unsafe { scraper.get() });
    time.unwrap_or_default()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn null_is_ignored() {
        // SAFETY: null is accepted
        unsafe { es_metadata_close(std::ptr::null()) };
    }
}
