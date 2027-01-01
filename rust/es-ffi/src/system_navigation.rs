//! The navigation of the view of the systems.

use crate::list::List;
use crate::text::{ByValue, Text};
use es_utils::system_navigation::{
    self, Action, BarKind, BarSystem, FastGroup, Info, InformationProbe, Keys, ListKind, Move,
};
use std::ffi::c_void;

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_systems_named_action(name: Text) -> Action {
    // SAFETY: guaranteed by the caller
    system_navigation::named(unsafe { name.get() })
}

#[no_mangle]
pub extern "C" fn es_systems_move_action(
    ByValue(kind): ByValue<ListKind>,
    horizontal: bool,
    is_zero: bool,
    quick: bool,
    keys: &Keys,
) -> Move {
    system_navigation::move_action(kind, horizontal, is_zero, quick, keys)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_systems_fast_group(
    sort: Text,
    manufacturer_supported: bool,
    cursor: i32,
    count: i32,
) -> FastGroup {
    // SAFETY: guaranteed by the caller
    let sort = unsafe { sort.get() };
    system_navigation::fast_group(sort, manufacturer_supported, cursor, count)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_systems_bar_kind(
    sort: Text,
    manufacturer_supported: bool,
    has_grid_groups: bool,
) -> BarKind {
    // SAFETY: guaranteed by the caller
    let sort = unsafe { sort.get() };
    system_navigation::bar_kind(sort, manufacturer_supported, has_grid_groups)
}

/// `EsBarSystem` of `es_rust_ui_views.h`.
#[repr(C)]
pub struct FfiBarSystem {
    visible: bool,
    is_collection: bool,
    full_name: Text,
    manufacturer: Text,
    hardware_type: Text,
    release_year: i32,
}

/// `EsBarEntry` of `es_rust_ui_views.h`.
#[repr(C)]
pub struct FfiBarEntry {
    label: Text,
    description: Text,
    index: i32,
    selected: bool,
}

/// Gives the entries of the navigation bar, one by call of `add`.
///
/// # Safety
/// The lists and their texts are valid, and `add` copies the entries before returning.
#[no_mangle]
pub unsafe extern "C" fn es_systems_bar_entries(
    ByValue(kind): ByValue<BarKind>,
    systems: List<FfiBarSystem>,
    selected: i32,
    collections: Text,
    unknown: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, entry: &FfiBarEntry),
) {
    // SAFETY: guaranteed by the caller
    let systems = unsafe { systems.get() };
    let systems: Vec<BarSystem> = systems
        .iter()
        .map(|system| BarSystem {
            visible: system.visible,
            is_collection: system.is_collection,
            // SAFETY: guaranteed by the caller
            full_name: unsafe { system.full_name.get() },
            // SAFETY: guaranteed by the caller
            manufacturer: unsafe { system.manufacturer.get() },
            // SAFETY: guaranteed by the caller
            hardware_type: unsafe { system.hardware_type.get() },
            release_year: system.release_year,
        })
        .collect();
    // SAFETY: guaranteed by the caller
    let (collections, unknown) = unsafe { (collections.get(), unknown.get()) };
    let selected = usize::try_from(selected).ok();
    for entry in system_navigation::bar_entries(kind, &systems, selected, collections, unknown) {
        let shown = FfiBarEntry {
            label: entry.label.as_slice().into(),
            description: entry.description.as_slice().into(),
            index: entry.index,
            selected: entry.selected,
        };
        // SAFETY: guaranteed by the caller, which copies the texts during the call
        unsafe { add(out, &shown) };
    }
}

/// `EsSystemsInfoHost` of `es_rust_ui_views.h`.
#[repr(C)]
pub struct InfoHost {
    context: *mut c_void,
    is_game_system: unsafe extern "C" fn(*mut c_void) -> bool,
    is_group_system: unsafe extern "C" fn(*mut c_void) -> bool,
    game_count: unsafe extern "C" fn(*mut c_void) -> i32,
    is_bundle: unsafe extern "C" fn(*mut c_void) -> bool,
    collection_count: unsafe extern "C" fn(*mut c_void) -> i32,
    is_platform_ignore: unsafe extern "C" fn(*mut c_void) -> bool,
    is_collection: unsafe extern "C" fn(*mut c_void) -> bool,
}

struct InfoCallbacks<'a> {
    host: &'a InfoHost,
}

// SAFETY of the calls: the functions only read the context.
impl InformationProbe for InfoCallbacks<'_> {
    fn is_game_system(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_game_system)(self.host.context) }
    }
    fn is_group_system(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_group_system)(self.host.context) }
    }
    fn game_count(&self) -> i32 {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.game_count)(self.host.context) }
    }
    fn is_bundle(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_bundle)(self.host.context) }
    }
    fn collection_count(&self) -> i32 {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.collection_count)(self.host.context) }
    }
    fn is_platform_ignore(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_platform_ignore)(self.host.context) }
    }
    fn is_collection(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_collection)(self.host.context) }
    }
}

/// The information about the selected system.
///
/// # Safety
/// `host` is valid, and its functions accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_systems_information(host: &InfoHost, count_only: bool) -> Info {
    system_navigation::information(&InfoCallbacks { host }, count_only)
}
