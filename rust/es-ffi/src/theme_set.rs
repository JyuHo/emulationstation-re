//! The rules of the theme sets. C++ keeps the folders, the map and the Settings.

use crate::text::{sink, Append, Text, Texts};
use es_utils::theme_set;
use std::ffi::c_void;

/// `EsThemeSetChoice` of `es_rust_theme_set.h`.
#[repr(C)]
pub struct Choice {
    pub found: bool,
    pub changed: bool,
    pub index: usize,
}

/// Whether the name of a folder starts with a dot.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_theme_set_hidden(name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    theme_set::hidden(unsafe { name.get() })
}

/// Gives the path of the theme of a system in a theme set.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_set_path(
    set_path: Text,
    system: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (set_path, system) = unsafe { (set_path.get(), system.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&theme_set::theme_path(set_path, system)) };
}

/// The chosen set of the names, in their order.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_theme_set_choose(names: Texts, selected: Text) -> Choice {
    // SAFETY: guaranteed by the caller
    let (names, selected) = unsafe { (names.get(), selected.get()) };
    match theme_set::choose(&names, selected) {
        Some((index, changed)) => Choice {
            found: true,
            changed,
            index,
        },
        None => Choice {
            found: false,
            changed: false,
            index: 0,
        },
    }
}
