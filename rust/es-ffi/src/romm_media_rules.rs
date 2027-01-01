//! The rules of the on-demand media cache of `RomM` and of the media downloads of a synchronization.

use crate::text::{Text, Texts};
use es_utils::romm_media_cache;
use es_utils::romm_media_worker::{self as rules, FAILURE_LIMIT};
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn es_romm_media_demand_limit() -> usize {
    romm_media_cache::DEMAND_LIMIT
}

/// Gives the order of the queue once `path` is requested: true for the new request, false with the place of an
/// older request of `paths` to keep.
///
/// # Safety
/// The texts are valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_media_demand_order(
    paths: Texts,
    path: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, is_new: bool, place: usize),
) {
    // SAFETY: guaranteed by the caller
    let (paths, path) = unsafe { (paths.get(), path.get()) };
    for entry in romm_media_cache::demand_order(&paths, path) {
        match entry {
            None => {
                // SAFETY: guaranteed by the caller; `add` copies the values
                unsafe { add(out, true, 0) }
            }
            Some(place) => {
                // SAFETY: guaranteed by the caller; `add` copies the value
                unsafe { add(out, false, place) }
            }
        }
    }
}

/// What a fetched media fills: 0 nothing, 1 the image shown, 2 the field of its media.
#[no_mangle]
pub extern "C" fn es_romm_media_apply_target(
    kind: i32,
    image_index: i32,
    image_only: bool,
    has_image: bool,
) -> u8 {
    rules::apply_target(kind, image_index, image_only, has_image) as u8
}

/// What the on-demand worker does with a type: 0 stop, 1 skip, 2 download.
#[no_mangle]
pub extern "C" fn es_romm_media_worker_step(stopped: bool, file_exists: bool) -> u8 {
    rules::worker_step(stopped, file_exists) as u8
}

/// Whether the on-demand worker keeps a queued request of `request_base_url`.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_media_worker_accepts_request(
    usable: bool,
    configured_base_url: Text,
    request_base_url: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (configured, request) = unsafe { (configured_base_url.get(), request_base_url.get()) };
    rules::worker_accepts_request(usable, configured, request)
}

/// Whether a download refreshes the game: success, or failure with the file already in place.
#[no_mangle]
pub extern "C" fn es_romm_media_worker_result(ok: bool, file_exists: bool) -> bool {
    rules::worker_result(ok, file_exists)
}

/// What a synchronization does with a media job: 0 stop the rest, 1 skip, 2 download.
#[no_mangle]
pub extern "C" fn es_romm_sync_media_start(
    cancelled: bool,
    fetches: bool,
    projected: u64,
    admit: u64,
) -> u8 {
    rules::sync_media_start(cancelled, fetches, projected, admit) as u8
}

/// Whether the download `done` of `total` is shown in the status.
#[no_mangle]
pub extern "C" fn es_romm_sync_media_progress(done: i32, total: i32) -> bool {
    rules::sync_media_progress(done, total)
}

/// The number of failures that stops the remaining media downloads when nothing was fetched.
#[no_mangle]
pub extern "C" fn es_romm_sync_media_failure_limit() -> i32 {
    FAILURE_LIMIT
}

/// Whether the failures reached the limit while nothing was fetched yet.
#[no_mangle]
pub extern "C" fn es_romm_sync_media_failures_stop(failures: i32, fetched: i32) -> bool {
    rules::sync_media_failures_stop(failures, fetched)
}

/// Whether a run that fetched medias marks the changes and notifies the player.
#[no_mangle]
pub extern "C" fn es_romm_sync_media_notifies(fetched: i32) -> bool {
    rules::sync_media_notifies(fetched)
}
