//! What exists on the disk, with the cache that all the threads of ES share. `use_cache` is the setting of ES.

use crate::text::Text;
use es_utils::disk::{self, Cache, State};
use std::ffi::c_void;
use std::sync::LazyLock;

static CACHE: LazyLock<Cache> = LazyLock::new(Cache::default);

#[repr(C)]
pub struct DiskState {
    exists: bool,
    is_folder: bool,
    is_file: bool,
    is_link: bool,
}

type AddItem = unsafe extern "C" fn(out: *mut c_void, path: Text, is_folder: bool, is_hidden: bool);

/// `refresh` looks at the disk even if the answer is known.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_disk_state(path: Text, use_cache: bool, refresh: bool) -> DiskState {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    let State {
        exists,
        is_folder,
        is_file,
        is_link,
    } = match (use_cache, refresh) {
        (false, _) => disk::state(path),
        (true, false) => CACHE.state(path),
        (true, true) => CACHE.refresh(path),
    };
    DiskState {
        exists,
        is_folder,
        is_file,
        is_link,
    }
}

/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_disk_is_hidden(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    disk::is_hidden(unsafe { path.get() })
}

/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_disk_forget(path: Text) {
    // SAFETY: guaranteed by the caller
    CACHE.forget(unsafe { path.get() });
}

#[no_mangle]
pub extern "C" fn es_disk_forget_all() {
    CACHE.clear();
}

/// Gives what is in a folder, hidden files included.
///
/// # Safety
/// The path is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_disk_list(
    folder: Text,
    use_cache: bool,
    out: *mut c_void,
    add: AddItem,
) {
    let cache = use_cache.then(|| &*CACHE);
    // SAFETY: guaranteed by the caller
    for item in disk::list(unsafe { folder.get() }, cache) {
        let is_hidden = disk::is_hidden(&item.path);
        // SAFETY: guaranteed by the caller; `add` copies the path
        unsafe { add(out, item.path.as_slice().into(), item.is_folder, is_hidden) }
    }
}

/// Gives what is in a folder and in the ones below.
///
/// # Safety
/// The path is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_disk_walk(
    folder: Text,
    hidden: bool,
    use_cache: bool,
    out: *mut c_void,
    add: AddItem,
) {
    let cache = use_cache.then(|| &*CACHE);
    let mut add = |item: &disk::Item| {
        let is_hidden = disk::is_hidden(&item.path);
        // SAFETY: guaranteed by the caller; `add` copies the path
        unsafe { add(out, item.path.as_slice().into(), item.is_folder, is_hidden) }
    };
    // SAFETY: guaranteed by the caller
    disk::walk(unsafe { folder.get() }, hidden, cache, &mut add);
}
