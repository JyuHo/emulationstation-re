//! What exists on the disk, with the cache that all the threads of ES share. `use_cache` is the setting of ES.

use crate::text::Text;
use es_utils::change::Changer;
use es_utils::disk::{self, Cache, State};
use std::ffi::c_void;
use std::sync::LazyLock;

static CACHE: LazyLock<Cache> = LazyLock::new(Cache::default);

pub(crate) fn cache() -> &'static Cache {
    &CACHE
}

/// For the files that Rust writes: they exist from now on.
pub(crate) fn forget(path: &[u8]) {
    CACHE.forget(path);
}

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

/// Without the cache, what changes would be unknown to it if it was used again: it starts from nothing then.
pub(crate) fn changer(use_cache: bool) -> Changer<'static> {
    if !use_cache {
        CACHE.clear();
    }
    Changer {
        cache: use_cache.then(|| &*CACHE),
    }
}

/// Creates a folder and the ones above it.
///
/// # Safety
/// The paths are valid.
#[no_mangle]
pub unsafe extern "C" fn es_disk_create_folder(path: Text, use_cache: bool) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { changer(use_cache).create_folder(path.get()) }.is_ok()
}

/// Removes an empty folder.
///
/// # Safety
/// The paths are valid.
#[no_mangle]
pub unsafe extern "C" fn es_disk_remove_folder(path: Text, use_cache: bool) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { changer(use_cache).remove_folder(path.get()) }.is_ok()
}

/// Removes a file, a link, or an empty folder.
///
/// # Safety
/// The paths are valid.
#[no_mangle]
pub unsafe extern "C" fn es_disk_remove(path: Text, use_cache: bool) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { changer(use_cache).remove(path.get()) }.is_ok()
}

/// Removes what is in a folder, but not what its links lead to.
///
/// # Safety
/// The paths are valid.
#[no_mangle]
pub unsafe extern "C" fn es_disk_empty_folder(path: Text, use_cache: bool) {
    // SAFETY: guaranteed by the caller
    unsafe { changer(use_cache).empty_folder(path.get()) }
}

/// Removes a folder with what is in it, but not what its links lead to.
///
/// # Safety
/// The paths are valid.
#[no_mangle]
pub unsafe extern "C" fn es_disk_remove_all(path: Text, use_cache: bool) {
    // SAFETY: guaranteed by the caller
    unsafe { changer(use_cache).remove_all(path.get()) }
}

/// Renames a file or a folder.
///
/// # Safety
/// The paths are valid.
#[no_mangle]
pub unsafe extern "C" fn es_disk_rename(
    from: Text,
    to: Text,
    overwrite: bool,
    use_cache: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { changer(use_cache).rename(from.get(), to.get(), overwrite) }.is_ok()
}

/// Copies a file, in a folder that is created if needed.
///
/// # Safety
/// The paths are valid.
#[no_mangle]
pub unsafe extern "C" fn es_disk_copy(from: Text, to: Text, use_cache: bool) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { changer(use_cache).copy(from.get(), to.get()) }.is_ok()
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;

    #[test]
    fn what_changes_without_the_cache_is_not_hidden_by_it() {
        let file = std::env::temp_dir().join(format!("es-disk-{}", std::process::id()));
        let path = file.to_str().unwrap().replace('\\', "/");
        assert!(!CACHE.state(path.as_bytes()).exists);
        changer(false).write(path.as_bytes(), b"").unwrap();
        assert!(CACHE.state(path.as_bytes()).exists);
        fs::remove_file(file).unwrap();
    }
}
