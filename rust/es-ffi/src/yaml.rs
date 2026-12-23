//! YAML files that C++ can change. A path is the names of the maps one in the other, then the key.

use crate::text::{sink, Append, Text};
use es_utils::yaml::{quote, Yaml};
use std::ffi::c_void;

#[repr(C)]
pub struct Path {
    keys: *const Text,
    count: usize,
}

impl Path {
    /// # Safety
    /// The path has `count` valid keys during `'a`.
    unsafe fn get<'a>(&self) -> Vec<&'a [u8]> {
        if self.count == 0 {
            return Vec::new();
        }
        // SAFETY: guaranteed by the caller
        let keys = unsafe { std::slice::from_raw_parts(self.keys, self.count) };
        // SAFETY: guaranteed by the caller
        keys.iter().map(|key| unsafe { key.get() }).collect()
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_yaml_parse(text: Text) -> *mut Yaml {
    // SAFETY: guaranteed by the caller
    Box::into_raw(Box::new(Yaml::parse(unsafe { text.get() })))
}

/// # Safety
/// `yaml` comes from `es_yaml_parse` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_yaml_close(yaml: *mut Yaml) {
    if !yaml.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(yaml) });
    }
}

/// # Safety
/// The path is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_yaml_get(
    yaml: &Yaml,
    path: Path,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (found, out) = unsafe { (yaml.get(&path.get()), sink(out, append)) };
    found.as_deref().map(out).is_some()
}

/// # Safety
/// The path is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_yaml_keys(yaml: &Yaml, path: Path, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { yaml.keys(&path.get()).for_each(sink(out, append)) }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_yaml_set_raw(yaml: &mut Yaml, path: Path, raw: Text) {
    // SAFETY: guaranteed by the caller
    unsafe { yaml.set_raw(&path.get(), raw.get()) }
}

/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_yaml_add_map(yaml: &mut Yaml, path: Path) {
    // SAFETY: guaranteed by the caller
    unsafe { yaml.add_map(&path.get()) }
}

/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_yaml_remove(yaml: &mut Yaml, path: Path) {
    // SAFETY: guaranteed by the caller
    unsafe { yaml.remove(&path.get()) }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_yaml_quote(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&quote(text.get())) }
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_yaml_to_text(yaml: &Yaml, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&yaml.to_text()) }
}
