//! The collections and the BIOS files that a server of `RomM` lists.

use crate::list::List;
use crate::text::{sink, Append, Text};
use es_utils::json::Json;
use es_utils::json_view::View;
use es_utils::os::OsStrExt;
use es_utils::{romm_bios, romm_collections};
use std::ffi::{c_void, OsStr};
use std::path::Path;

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
pub struct SnapshotGame {
    system: Text,
    file: Text,
}

#[repr(C)]
pub struct SnapshotCollection {
    key: Text,
    smart: bool,
    favorite: bool,
    mine: bool,
    owner: Text,
    name: Text,
    updated: Text,
    games: *const SnapshotGame,
    games_count: usize,
}

/// Writes `collections.xml`.
///
/// # Safety
/// The path and the texts are valid, and each collection has `games_count` games.
#[no_mangle]
pub unsafe extern "C" fn es_romm_collections_write(
    file: Text,
    collections: *const SnapshotCollection,
    count: usize,
) -> bool {
    // SAFETY: guaranteed by the caller
    let path = unsafe { file.get() };
    let collections = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(collections, count) }
    };
    let stored: Vec<romm_collections::Stored> = collections
        .iter()
        .map(|collection| {
            let games = if collection.games_count == 0 {
                &[]
            } else {
                // SAFETY: guaranteed by the caller
                unsafe { std::slice::from_raw_parts(collection.games, collection.games_count) }
            };
            romm_collections::Stored {
                // SAFETY: guaranteed by the caller
                key: unsafe { collection.key.get() }.to_vec(),
                smart: collection.smart,
                favorite: collection.favorite,
                mine: collection.mine,
                // SAFETY: guaranteed by the caller
                owner: unsafe { collection.owner.get() }.to_vec(),
                // SAFETY: guaranteed by the caller
                name: unsafe { collection.name.get() }.to_vec(),
                // SAFETY: guaranteed by the caller
                updated: unsafe { collection.updated.get() }.to_vec(),
                games: games
                    .iter()
                    .map(|game| {
                        // SAFETY: guaranteed by the caller
                        unsafe { (game.system.get().to_vec(), game.file.get().to_vec()) }
                    })
                    .collect(),
            }
        })
        .collect();
    let is_saved = romm_collections::write_snapshot(Path::new(OsStr::from_bytes(path)), &stored);
    if is_saved {
        crate::disk::forget(path);
    }
    is_saved
}

/// Reads `collections.xml` and gives each collection to `add`.
///
/// # Safety
/// The path is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_collections_read(
    file: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, collection: &SnapshotCollection),
) -> bool {
    // SAFETY: guaranteed by the caller
    let path = unsafe { file.get() };
    let Some(collections) =
        romm_collections::read_snapshot_file(Path::new(OsStr::from_bytes(path)))
    else {
        return false;
    };
    for collection in collections {
        let games: Vec<SnapshotGame> = collection
            .games
            .iter()
            .map(|(system, file)| SnapshotGame {
                system: system.as_slice().into(),
                file: file.as_slice().into(),
            })
            .collect();
        let data = SnapshotCollection {
            key: collection.key.as_slice().into(),
            smart: collection.smart,
            favorite: collection.favorite,
            mine: collection.mine,
            owner: collection.owner.as_slice().into(),
            name: collection.name.as_slice().into(),
            updated: collection.updated.as_slice().into(),
            games: games.as_ptr(),
            games_count: games.len(),
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &data) }
    }
    true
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
