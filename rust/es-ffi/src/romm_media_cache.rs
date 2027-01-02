//! Which medias of the `RomM` library stay on the disk.

use crate::list::List;
use crate::text::{Text, Texts};
use es_utils::romm_media_cache::{self as cache, Cached, Media};
use es_utils::romm_viewed;
use std::ffi::c_void;

#[derive(Default)]
#[repr(C)]
pub struct Disk {
    total: u64,
    available: u64,
}

impl From<&Disk> for cache::Disk {
    fn from(disk: &Disk) -> Self {
        Self {
            total: disk.total,
            available: disk.available,
        }
    }
}

#[repr(C)]
pub struct MediaData {
    name: Text,
    viewed: i64,
    size: i64,
    kind: i32,
    game: i32,
    is_pinned: bool,
}

#[repr(C)]
pub struct CachedData {
    name: Text,
    size: u64,
    kind: i32,
}

#[repr(C)]
pub struct Plan {
    downloads: List<usize>,
    removals: List<usize>,
    usage: u64,
    limit: u64,
    full: u64,
}

/// `image` is the kind that the lists show, or less than 0.
#[no_mangle]
pub extern "C" fn es_romm_media_tier(kind: i32, image: i32) -> i32 {
    cache::tier(kind, (image >= 0).then_some(image))
}

/// `disk` is null if it is not known.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_media_limit(
    setting: Text,
    disk: Option<&Disk>,
    usage: u64,
) -> u64 {
    // SAFETY: guaranteed by the caller
    cache::limit(unsafe { setting.get() }, disk.map(Into::into), usage)
}

/// # Safety
/// The texts and the lists are valid, and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_media_plan(
    medias: List<MediaData>,
    files: List<CachedData>,
    image: i32,
    setting: Text,
    disk: Option<&Disk>,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, plan: &Plan),
) {
    // SAFETY: guaranteed by the caller
    let (medias, files, setting) = unsafe { (medias.get(), files.get(), setting.get()) };
    let medias = medias.iter().map(|media| Media {
        // SAFETY: guaranteed by the caller
        name: unsafe { media.name.get() },
        kind: media.kind,
        game: media.game,
        viewed: media.viewed,
        size: media.size,
        is_pinned: media.is_pinned,
    });
    let files = files.iter().map(|file| Cached {
        // SAFETY: guaranteed by the caller
        name: unsafe { file.name.get() },
        kind: file.kind,
        size: file.size,
    });
    let plan = cache::plan(
        &medias.collect::<Vec<_>>(),
        &files.collect::<Vec<_>>(),
        (image >= 0).then_some(image),
        setting,
        disk.map(Into::into),
    );
    let plan = Plan {
        downloads: plan.downloads[..].into(),
        removals: plan.removals[..].into(),
        usage: plan.usage,
        limit: plan.limit,
        full: plan.full,
    };
    // SAFETY: guaranteed by the caller; `set` copies the lists
    unsafe { set(out, &plan) }
}

/// Notes when a game was shown in a list (`when` in seconds since 1970).
#[no_mangle]
pub extern "C" fn es_romm_viewed_note(rom_id: i32, when: i64) {
    romm_viewed::note(rom_id, when);
}

#[no_mangle]
pub extern "C" fn es_romm_viewed_last(rom_id: i32) -> i64 {
    romm_viewed::last(rom_id)
}

/// Loads the viewed times of `file` when it is not the one that is loaded.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_viewed_load(file: Text) {
    // SAFETY: guaranteed by the caller
    romm_viewed::load(unsafe { file.get() });
}

#[no_mangle]
pub extern "C" fn es_romm_viewed_save() {
    romm_viewed::save();
}

/// The media types fetched from the library, the ones that matter most first. `wanted` has one flag per media.
///
/// # Safety
/// `wanted` has one flag per media and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_media_wanted_types(
    wanted: *const u8,
    image: i32,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, kind: i32),
) {
    let wanted: Vec<bool> = (0..es_utils::romm_medias::COUNT)
        .map(|index| {
            // SAFETY: guaranteed by the caller
            unsafe { *wanted.add(index) != 0 }
        })
        .collect();
    for kind in cache::wanted_types(&wanted, (image >= 0).then_some(image)) {
        // SAFETY: guaranteed by the caller; `add` copies the value
        unsafe { add(out, i32::try_from(kind).unwrap_or(0)) }
    }
}

/// The types that are missing from the cache, in their order.
///
/// # Safety
/// The lists, callback and `add` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_media_missing_types(
    types: *const i32,
    count: usize,
    directories: Texts,
    files: Texts,
    exists: unsafe extern "C" fn(path: Text) -> bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, kind: i32),
) {
    let types = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(types, count) }
    };
    // SAFETY: guaranteed by the caller
    let (directories, files) = unsafe { (directories.get(), files.get()) };
    for kind in cache::missing_types(types, &directories, &files, |path| {
        // SAFETY: the callback accepts any path and only uses it during the call
        unsafe { exists(path.into()) }
    }) {
        // SAFETY: guaranteed by the caller; `add` copies the value
        unsafe { add(out, kind) }
    }
}
