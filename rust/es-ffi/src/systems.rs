//! What `es_systems.cfg` says of the systems, and their order in the menu.

use crate::list::List;
use crate::text::{sink, Append, Text, Texts};
use es_utils::systems::{cores, emulators, order, Sorted, System};
use es_utils::xml_tree::Tree;
use std::ffi::c_void;

/// `EsSystem` of `es_rust.h`.
#[repr(C)]
pub struct SystemData {
    name: Text,
    full_name: Text,
    manufacturer: Text,
    year: i32,
    hardware: Text,
    theme: Text,
    path: Text,
    command: Text,
    group: Text,
    extensions: Texts,
    platforms: List<u32>,
    unknown_platforms: Texts,
}

/// `EsSystemEmulator` of `es_rust.h`.
#[repr(C)]
pub struct EmulatorData {
    name: Text,
    command: Text,
    incompatible_extensions: Texts,
}

/// `EsSystemCore` of `es_rust.h`.
#[repr(C)]
pub struct CoreData {
    name: Text,
    command: Text,
    incompatible_extensions: Texts,
    has_netplay: bool,
    is_default: bool,
}

/// `EsSortedSystem` of `es_rust.h`.
#[repr(C)]
pub struct SortedData {
    name: Text,
    full_name: Text,
    manufacturer: Text,
    hardware: Text,
    year: i32,
    is_collection: bool,
}

fn texts<'a, T: AsRef<[u8]> + 'a>(items: impl IntoIterator<Item = &'a T>) -> Vec<Text> {
    let items = items.into_iter();
    items.map(|item| item.as_ref().into()).collect()
}

/// Gives a `<system>` to `add`.
///
/// # Safety
/// `add` accepts `out`, and copies what it keeps.
#[no_mangle]
pub unsafe extern "C" fn es_system_read(
    tree: &Tree,
    node: u32,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, system: &SystemData),
) {
    let system = System::read(tree, node);
    let extensions = texts(&system.extensions);
    let platforms: Vec<u32> = system.platforms.into_iter().collect();
    let unknown = texts(&system.unknown_platforms);
    let data = SystemData {
        name: system.name.into(),
        full_name: system.full_name.into(),
        manufacturer: system.manufacturer.into(),
        year: system.year,
        hardware: system.hardware.into(),
        theme: system.theme.into(),
        path: system.path.into(),
        command: system.command.into(),
        group: system.group.into(),
        extensions: extensions[..].into(),
        platforms: platforms[..].into(),
        unknown_platforms: unknown[..].into(),
    };
    // SAFETY: guaranteed by the caller
    unsafe { add(out, &data) }
}

/// Gives each emulator of a `<system>` to `add`, then its cores to `add_core`.
///
/// # Safety
/// The functions accept `out`, and copy what they keep.
#[no_mangle]
pub unsafe extern "C" fn es_system_emulators(
    tree: &Tree,
    system: u32,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, emulator: &EmulatorData),
    add_core: unsafe extern "C" fn(out: *mut c_void, core: &CoreData),
) {
    for emulator in emulators(tree, system) {
        let extensions = texts(&emulator.incompatible_extensions);
        let data = EmulatorData {
            name: emulator.name.into(),
            command: emulator.command.into(),
            incompatible_extensions: extensions[..].into(),
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &data) }
        for core in cores(tree, emulator.node) {
            let extensions = texts(&core.incompatible_extensions);
            let data = CoreData {
                name: core.name.into(),
                command: core.command.into(),
                incompatible_extensions: extensions[..].into(),
                has_netplay: core.has_netplay,
                is_default: core.is_default,
            };
            // SAFETY: guaranteed by the caller
            unsafe { add_core(out, &data) }
        }
    }
}

/// Writes the places of the systems once they are sorted.
///
/// # Safety
/// The systems and the texts are valid, and `places` has room for as many numbers as there are systems.
#[no_mangle]
pub unsafe extern "C" fn es_system_order(
    systems: List<SortedData>,
    sort: Text,
    has_manufacturers: bool,
    has_all_systems: bool,
    places: *mut u32,
) {
    // SAFETY: guaranteed by the caller
    let (systems, sort) = unsafe { (systems.get(), sort.get()) };
    let systems = systems.iter().map(|system| {
        // SAFETY: guaranteed by the caller
        unsafe {
            Sorted {
                name: system.name.get(),
                full_name: system.full_name.get(),
                manufacturer: system.manufacturer.get(),
                hardware: system.hardware.get(),
                year: system.year,
                is_collection: system.is_collection,
            }
        }
    });
    let systems: Vec<Sorted> = systems.collect();
    let sorted = order(&systems, sort, has_manufacturers, has_all_systems);
    // SAFETY: guaranteed by the caller
    unsafe { std::ptr::copy_nonoverlapping(sorted.as_ptr(), places, sorted.len()) };
}

/// Gives the full name of each system of a `<systemList>`.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_full_names(
    tree: &Tree,
    list: u32,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add) };
    for name in es_utils::systems::full_names(tree, list) {
        add(name);
    }
}
