//! The files `es_systems*.cfg`.

use crate::text::{sink, Append, Text, Texts};
use es_utils::system_config::{self, Emulator, Paths};
use es_utils::xml_tree::Tree;
use std::ffi::c_void;

/// Adds the systems of another document to the ones of `tree`.
#[no_mangle]
pub extern "C" fn es_systems_merge(
    tree: &mut Tree,
    systems: u32,
    other: &Tree,
    other_systems: u32,
) {
    system_config::merge(tree, systems, other, other_systems);
}

#[repr(C)]
pub struct PathsData {
    config: Text,
    main_file: Text,
    games: Text,
    roots: Texts,
}

/// Adds an installed emulator to the files of its systems. If it fails, `append` receives why.
///
/// # Safety
/// The texts are valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_systems_install(
    id: Text,
    systems: Texts,
    command: Texts,
    paths: &PathsData,
    error: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (emulator, paths) = unsafe {
        let emulator = Emulator {
            id: id.get(),
            systems: systems.get(),
            command: command.get(),
        };
        let paths = Paths {
            config: paths.config.get(),
            main_file: paths.main_file.get(),
            games: paths.games.get(),
            roots: paths.roots.get(),
        };
        (emulator, paths)
    };
    // SAFETY: guaranteed by the caller
    unsafe { report(system_config::install(&emulator, &paths), error, append) }
}

/// Removes an emulator from the files of a folder. If it fails, `append` receives why.
///
/// # Safety
/// The texts are valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_systems_uninstall(
    id: Text,
    config: Text,
    error: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe {
        let result = system_config::uninstall(id.get(), config.get());
        report(result, error, append)
    }
}

/// Gives its new command to an installed emulator, after its folder was moved. If it fails, `append` receives why.
///
/// # Safety
/// The texts are valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_systems_follow(
    id: Text,
    command: Texts,
    config: Text,
    error: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe {
        let result = system_config::follow(id.get(), &command.get(), config.get());
        report(result, error, append)
    }
}

/// # Safety
/// `append` accepts `error`.
unsafe fn report(result: Result<(), String>, error: *mut c_void, append: Append) -> bool {
    if let Err(message) = &result {
        // SAFETY: guaranteed by the caller
        unsafe { sink(error, append)(message.as_bytes()) }
    }
    result.is_ok()
}

/// Whether the systems can be loaded on several threads.
#[no_mangle]
pub extern "C" fn es_system_can_load_threaded(
    hardware_threads: u32,
    threaded_loading: bool,
) -> bool {
    system_config::can_load_threaded(hardware_threads, threaded_loading)
}

/// The hashes to check when ES starts.
#[no_mangle]
pub extern "C" fn es_hasher_startup_kind(
    cheevos_check: bool,
    netplay_enabled: bool,
    netplay_check: bool,
) -> u32 {
    system_config::startup_hash_kind(cheevos_check, netplay_enabled, netplay_check)
}
