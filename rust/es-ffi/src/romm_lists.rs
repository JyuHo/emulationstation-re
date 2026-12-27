//! The collections and the BIOS files that a server of `RomM` lists.

use crate::list::List;
use crate::text::{sink, Append, Text};
use es_utils::json::Json;
use es_utils::json_view::View;
use es_utils::{romm_bios, romm_collections};
use std::ffi::c_void;

#[repr(C)]
pub struct CollectionData {
    key: Text,
    owner: Text,
    name: Text,
    updated: Text,
    games: List<i32>,
    is_favorite: bool,
    is_mine: bool,
}

/// Gives the collections of an answer. `user` is negative if it is not known.
///
/// # Safety
/// `node` is in the document, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_collections(
    json: &Json,
    node: usize,
    is_smart: bool,
    user: i64,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, collection: &CollectionData),
) {
    let user = (user >= 0).then_some(user);
    for collection in romm_collections::read(View::at(json, node), is_smart, user) {
        let data = CollectionData {
            key: collection.key.as_bytes().into(),
            owner: collection.owner.into(),
            name: collection.name.into(),
            updated: collection.updated.into(),
            games: collection.games.as_slice().into(),
            is_favorite: collection.is_favorite,
            is_mine: collection.is_mine,
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &data) }
    }
}

/// Gives the name of a collection that is shown.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_collection_label(
    name: Text,
    owner: Text,
    is_mine: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (name, owner) = unsafe { (name.get(), owner.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&romm_collections::label(name, owner, is_mine)) }
}

/// Gives the name for a file.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_collection_file(name: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&romm_collections::file_name(name.get())) }
}

/// Gives the first name that is free.
///
/// # Safety
/// The text is valid, `append` accepts `out` and `is_taken` its context.
#[no_mangle]
pub unsafe extern "C" fn es_romm_collection_free_name(
    name: Text,
    context: *const c_void,
    is_taken: unsafe extern "C" fn(context: *const c_void, name: Text) -> bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let is_taken = |name: &[u8]| unsafe { is_taken(context, name.into()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&romm_collections::free_name(name.get(), is_taken)) }
}

#[repr(C)]
pub struct ServerFileData {
    id: i32,
    platform: i32,
    name: Text,
    md5: Text,
    size: i64,
}

/// Gives the BIOS files of an answer.
///
/// # Safety
/// `node` is in the document, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_server_files(
    json: &Json,
    node: usize,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, file: &ServerFileData),
) {
    for file in romm_bios::server_files(View::at(json, node)) {
        let data = ServerFileData {
            id: file.id,
            platform: file.platform,
            name: file.name.into(),
            md5: file.md5.as_slice().into(),
            size: file.size,
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &data) }
    }
}
