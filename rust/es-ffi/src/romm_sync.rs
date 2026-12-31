//! The synchronization of the saves with `RomM`.

use crate::list::List;
use crate::text::{sink, Append, Text, Texts};
use es_utils::romm_sync::{self, Local, Policy, Step};
use es_utils::romm_sync_run;
use std::ffi::c_void;

/// A save or a saved state on this device
#[repr(C)]
pub struct LocalSave {
    game: i32,
    file_name: Text,
    slot: Text,
    emulator: Text,
    hash: Text,
    updated_at: Text,
    size: i64,
}

/// The request that asks the server what to do.
///
/// # Safety
/// The texts and the lists are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sync_request(
    device: Text,
    saves: List<LocalSave>,
    games: List<i32>,
    emulators: Texts,
    out: *mut c_void,
    append: Append,
) {
    let local = |save: &LocalSave| {
        // SAFETY: guaranteed by the caller
        unsafe {
            Local {
                game: save.game,
                file_name: save.file_name.get(),
                slot: save.slot.get(),
                emulator: save.emulator.get(),
                hash: save.hash.get(),
                updated_at: save.updated_at.get(),
                size: save.size,
            }
        }
    };
    // SAFETY: guaranteed by the caller
    let (device, saves, games) = unsafe { (device.get(), saves.get(), games.get()) };
    // SAFETY: guaranteed by the caller
    let (emulators, mut out) = unsafe { (emulators.get(), sink(out, append)) };
    let saves: Vec<_> = saves.iter().map(local).collect();
    out(&romm_sync::request(device, &saves, games, &emulators));
}

/// What to do of an answer of the server. A policy that is not known lets the user choose.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sync_step(
    action: Text,
    slot: Text,
    policy: u8,
    is_here: bool,
    has_place: bool,
) -> Step {
    let policy = match policy {
        1 => Policy::KeepLocal,
        2 => Policy::UseServer,
        _ => Policy::Skip,
    };
    // SAFETY: guaranteed by the caller
    let (action, slot) = unsafe { (action.get(), slot.get()) };
    romm_sync::step(action, slot, policy, is_here, has_place)
}

#[repr(C)]
pub struct SnapshotRecordData {
    rom_id: i32,
    system: Text,
    file_name: Text,
    in_playlist: i32,
    media_url: Texts,
    media_files: Texts,
}

struct Prepared<'a> {
    urls: Vec<&'a [u8]>,
    files: Vec<&'a [u8]>,
}

fn with_records<R>(
    data: &[SnapshotRecordData],
    work: impl FnOnce(&[romm_sync_run::SnapshotRecord<'_>]) -> R,
) -> R {
    let mut prepared = Vec::with_capacity(data.len());
    for item in data {
        // SAFETY: guaranteed by the caller
        let urls = unsafe { item.media_url.get() };
        // SAFETY: guaranteed by the caller
        let files = unsafe { item.media_files.get() };
        prepared.push(Prepared { urls, files });
    }
    let records: Vec<romm_sync_run::SnapshotRecord<'_>> = data
        .iter()
        .zip(&prepared)
        .map(|(item, media)| romm_sync_run::SnapshotRecord {
            rom_id: item.rom_id,
            // SAFETY: guaranteed by the caller
            system: unsafe { item.system.get() },
            // SAFETY: guaranteed by the caller
            file_name: unsafe { item.file_name.get() },
            in_playlist: item.in_playlist,
            media_url: &media.urls,
            media_files: &media.files,
        })
        .collect();
    work(&records)
}

unsafe fn slice<'a, T>(data: *const T, count: usize) -> &'a [T] {
    if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(data, count) }
    }
}

/// Whether the media of two records differ.
///
/// # Safety
/// The lists are valid and have one text per media.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sync_media_changed(
    urls_a: Texts,
    files_a: Texts,
    urls_b: Texts,
    files_b: Texts,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (urls_a, files_a, urls_b, files_b) =
        unsafe { (urls_a.get(), files_a.get(), urls_b.get(), files_b.get()) };
    let a = romm_sync_run::SnapshotRecord {
        rom_id: 0,
        system: b"",
        file_name: b"",
        in_playlist: 0,
        media_url: &urls_a,
        media_files: &files_a,
    };
    let b = romm_sync_run::SnapshotRecord {
        rom_id: 0,
        system: b"",
        file_name: b"",
        in_playlist: 0,
        media_url: &urls_b,
        media_files: &files_b,
    };
    romm_sync_run::media_changed(&a, &b)
}

#[repr(C)]
pub struct ChangesData {
    added: i32,
    removed: i32,
    media_changed: bool,
    changed: bool,
    notify: u8,
}

/// The changes between the previous and the new snapshots.
///
/// # Safety
/// The records and their texts are valid for the call.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sync_changes(
    previous: *const SnapshotRecordData,
    previous_count: usize,
    records: *const SnapshotRecordData,
    records_count: usize,
    collections_changed: bool,
    out: &mut ChangesData,
) {
    // SAFETY: guaranteed by the caller
    let previous = unsafe { slice(previous, previous_count) };
    // SAFETY: guaranteed by the caller
    let records = unsafe { slice(records, records_count) };
    let result = with_records(previous, |previous| {
        with_records(records, |records| {
            romm_sync_run::changes(previous, records, collections_changed)
        })
    });
    *out = ChangesData {
        added: result.added,
        removed: result.removed,
        media_changed: result.media_changed,
        changed: result.changed,
        notify: result.notify,
    };
}

/// Gives the cached medias whose URL changed.
///
/// # Safety
/// The records, texts and callback are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sync_stale_media(
    previous: *const SnapshotRecordData,
    previous_count: usize,
    records: *const SnapshotRecordData,
    records_count: usize,
    directories: Texts,
    is_directory: unsafe extern "C" fn(path: Text) -> bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, path: Text),
) {
    // SAFETY: guaranteed by the caller
    let previous = unsafe { slice(previous, previous_count) };
    // SAFETY: guaranteed by the caller
    let records = unsafe { slice(records, records_count) };
    // SAFETY: guaranteed by the caller
    let directories = unsafe { directories.get() };
    let paths = with_records(previous, |previous| {
        with_records(records, |records| {
            romm_sync_run::stale_media_paths(previous, records, &directories, |directory| {
                // SAFETY: the callback accepts any path and only uses it during the call
                unsafe { is_directory(directory.into()) }
            })
        })
    });
    for path in paths {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, path.as_slice().into()) }
    }
}

/// Gives the games whose medias the cache may hold and the pinned ones.
///
/// # Safety
/// The records, texts and callbacks are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sync_candidates(
    records: *const SnapshotRecordData,
    records_count: usize,
    hidden_systems: Texts,
    collections_keys: Texts,
    snapshot: Text,
    system_context: *mut c_void,
    system_path: unsafe extern "C" fn(
        context: *mut c_void,
        system: Text,
        out: *mut c_void,
        append: Append,
    ),
    exists: unsafe extern "C" fn(path: Text) -> bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, rom_id: i32, pinned: bool),
) {
    // SAFETY: guaranteed by the caller
    let records = unsafe { slice(records, records_count) };
    // SAFETY: guaranteed by the caller
    let (hidden, keys) = unsafe { (hidden_systems.get(), collections_keys.get()) };
    // SAFETY: guaranteed by the caller
    let snapshot = unsafe { snapshot.get() };
    let candidates = with_records(records, |records| {
        romm_sync_run::candidates(
            records,
            &hidden,
            &keys,
            snapshot,
            |system| {
                let mut path = Vec::new();
                // SAFETY: guaranteed by the caller; the callback appends to `path`
                unsafe {
                    system_path(
                        system_context,
                        system.into(),
                        (&raw mut path).cast(),
                        crate::text::append_to_vec,
                    )
                };
                path
            },
            |path| {
                // SAFETY: the callback accepts any path and only uses it during the call
                unsafe { exists(path.into()) }
            },
        )
    });
    for rom_id in candidates.games {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, rom_id, false) }
    }
    for rom_id in candidates.pinned {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, rom_id, true) }
    }
}

/// Gives the XML snapshot files to remove because no new snapshot was written for them.
///
/// # Safety
/// The lists and callback are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sync_stale_snapshots(
    files: Texts,
    written: Texts,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, path: Text),
) {
    // SAFETY: guaranteed by the caller
    let (files, written) = unsafe { (files.get(), written.get()) };
    for path in romm_sync_run::stale_snapshot_files(&files, &written) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, path.as_slice().into()) }
    }
}

#[no_mangle]
pub extern "C" fn es_romm_sync_can_retry(ok: bool, cancelled: bool, unauthorized: bool) -> bool {
    romm_sync_run::can_retry(ok, cancelled, unauthorized)
}

#[no_mangle]
pub extern "C" fn es_romm_sync_page_finished(
    count: i32,
    total: i64,
    offset: i32,
    page_size: i32,
) -> bool {
    romm_sync_run::page_finished(count, total, offset, page_size)
}

#[no_mangle]
pub extern "C" fn es_romm_stored_media_failure(status: i32, cancelled: bool) -> u8 {
    romm_sync_run::stored_media_failure(status, cancelled)
}
