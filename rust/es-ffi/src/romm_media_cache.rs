//! Which medias of the `RomM` library stay on the disk.

use crate::list::List;
use crate::text::Text;
use es_utils::romm_media_cache::{self as cache, Cached, Media};
use es_utils::romm_viewed;
use std::ffi::c_void;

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
