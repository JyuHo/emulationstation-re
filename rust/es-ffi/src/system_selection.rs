//! The visibility, groups and lookups of the systems.

use crate::text::{append_to_vec, Append, Text};
use es_utils::system_selection;
use std::ffi::c_void;

type TextOut = unsafe extern "C" fn(
    context: *mut c_void,
    handle: *mut c_void,
    out: *mut c_void,
    append: Append,
);
type NameAdd = unsafe extern "C" fn(out: *mut c_void, name: Text);

/// `EsSystemSelectionHost` of `es_rust_system_selection.h`.
#[repr(C)]
pub struct Host {
    context: *mut c_void,
    is_collection: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    is_group_system: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    is_game_system: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    is_hidden: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    name: TextOut,
    group: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append) -> bool,
    auto_ungroup: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    bool_setting: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    is_ui_mode_full: unsafe extern "C" fn(*mut c_void) -> bool,
    load_empty_systems: unsafe extern "C" fn(*mut c_void) -> bool,
    total_games: unsafe extern "C" fn(*mut c_void, *mut c_void) -> i32,
    has_theme: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    system_count: unsafe extern "C" fn(*mut c_void) -> usize,
    system_at: unsafe extern "C" fn(*mut c_void, usize) -> *mut c_void,
    random: unsafe extern "C" fn(*mut c_void, usize) -> usize,
}

fn collect_text(callback: TextOut, context: *mut c_void, handle: *mut c_void) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
    unsafe {
        callback(context, handle, (&raw mut out).cast(), append_to_vec);
    }
    out
}

struct Callbacks<'a> {
    host: &'a Host,
}

impl system_selection::Host for Callbacks<'_> {
    type Node = usize;

    fn is_collection(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_collection)(self.host.context, system as *mut c_void) }
    }

    fn is_group_system(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_group_system)(self.host.context, system as *mut c_void) }
    }

    fn is_game_system(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_game_system)(self.host.context, system as *mut c_void) }
    }

    fn is_hidden(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_hidden)(self.host.context, system as *mut c_void) }
    }

    fn name(&self, system: usize) -> Vec<u8> {
        collect_text(self.host.name, self.host.context, system as *mut c_void)
    }

    fn group(&self, system: usize) -> Option<Vec<u8>> {
        let mut out = Vec::new();
        // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
        let present = unsafe {
            (self.host.group)(
                self.host.context,
                system as *mut c_void,
                (&raw mut out).cast(),
                append_to_vec,
            )
        };
        present.then_some(out)
    }

    fn auto_ungroup(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.auto_ungroup)(self.host.context, system as *mut c_void) }
    }

    fn bool_setting(&self, key: &[u8]) -> bool {
        // SAFETY: the key is valid during the call and the callback does not keep it
        unsafe { (self.host.bool_setting)(self.host.context, key.into()) }
    }

    fn is_ui_mode_full(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_ui_mode_full)(self.host.context) }
    }

    fn load_empty_systems(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.load_empty_systems)(self.host.context) }
    }

    fn total_games(&self, system: usize) -> i32 {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.total_games)(self.host.context, system as *mut c_void) }
    }

    fn has_theme(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.has_theme)(self.host.context, system as *mut c_void) }
    }

    fn system_count(&self) -> usize {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.system_count)(self.host.context) }
    }

    fn system_at(&self, place: usize) -> usize {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.system_at)(self.host.context, place) as usize }
    }

    fn random(&self, count: usize) -> usize {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.random)(self.host.context, count) }
    }
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_system_is_ungrouped(host: &Host, system: *mut c_void) -> bool {
    if system.is_null() {
        return false;
    }
    let callbacks = Callbacks { host };
    system_selection::is_ungrouped(&callbacks, system as usize)
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_system_is_group_child(host: &Host, system: *mut c_void) -> bool {
    if system.is_null() {
        return false;
    }
    let callbacks = Callbacks { host };
    system_selection::is_group_child(&callbacks, system as usize)
}

/// # Safety
/// The host is valid, the group is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_group_child_names(
    host: &Host,
    group: Text,
    out: *mut c_void,
    add: NameAdd,
) {
    let callbacks = Callbacks { host };
    // SAFETY: guaranteed by the caller
    let group = unsafe { group.get() };
    for name in system_selection::group_child_names(&callbacks, group) {
        // SAFETY: guaranteed by the caller; `add` copies the text during the call
        unsafe { add(out, name.as_slice().into()) };
    }
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_system_parent_group(host: &Host, system: *mut c_void) -> *mut c_void {
    if system.is_null() {
        return std::ptr::null_mut();
    }
    let callbacks = Callbacks { host };
    system_selection::parent_group(&callbacks, system as usize) as *mut c_void
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_system_is_visible(host: &Host, system: *mut c_void) -> bool {
    if system.is_null() {
        return false;
    }
    let callbacks = Callbacks { host };
    system_selection::is_visible(&callbacks, system as usize)
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_system_random(host: &Host) -> *mut c_void {
    let callbacks = Callbacks { host };
    system_selection::random_system(&callbacks)
        .map_or(std::ptr::null_mut(), |system| system as *mut c_void)
}

/// # Safety
/// The host is valid, the text is valid, and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_system_by_name(host: &Host, name: Text) -> *mut c_void {
    let callbacks = Callbacks { host };
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    system_selection::find_system(&callbacks, name)
        .map_or(std::ptr::null_mut(), |system| system as *mut c_void)
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_system_first_visible(host: &Host) -> *mut c_void {
    let callbacks = Callbacks { host };
    system_selection::first_visible_system(&callbacks)
        .map_or(std::ptr::null_mut(), |system| system as *mut c_void)
}
