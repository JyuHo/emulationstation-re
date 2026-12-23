//! The pictures around the games, for the launcher.

use crate::text::{sink, Append, Text, Texts};
use es_utils::decorations::{child, overlay, Kind, Search};
use std::ffi::{c_void, OsStr};
use std::os::unix::ffi::OsStrExt;
use std::path::{Path, PathBuf};

fn path(text: &[u8]) -> &Path {
    Path::new(OsStr::from_bytes(text))
}

fn kind(is_image: bool) -> Kind {
    if is_image {
        Kind::Image
    } else {
        Kind::Overlay
    }
}

/// # Safety
/// `append` accepts `out`.
unsafe fn give(found: Option<PathBuf>, out: *mut c_void, append: Append) -> bool {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    found.map(|path| out(path.as_os_str().as_bytes())).is_some()
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_decoration_child(
    folder: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { give(child(path(folder.get()), name.get()), out, append) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_decoration_overlay(
    folder: Text,
    name: Text,
    is_image: bool,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe {
        let found = overlay(path(folder.get()), name.get(), kind(is_image));
        give(found, out, append)
    }
}

#[repr(C)]
pub struct DecorationSearch {
    roots: Texts,
    system: Text,
    game: Text,
    choice: Text,
    is_image: bool,
    is_standalone: bool,
}

/// # Safety
/// The texts of the search are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_decoration_find(
    search: &DecorationSearch,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe {
        let wanted = Search {
            roots: search.roots.get().into_iter().map(path).collect(),
            system: search.system.get(),
            game: search.game.get(),
            kind: kind(search.is_image),
        };
        let found = wanted.find(search.choice.get(), search.is_standalone);
        give(found, out, append)
    }
}
