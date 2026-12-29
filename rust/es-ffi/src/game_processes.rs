//! The programs of a running game.

use crate::list::List;
use crate::settings::to_path;
use crate::text::{sink, Append, Text};
use es_utils::game_processes::{game, is_running, matching, name, tree, PROC};
use std::ffi::c_void;
use std::path::Path;

type AddProcess = unsafe extern "C" fn(out: *mut c_void, id: i32);

/// `/proc`, or another folder for the tests.
///
/// # Safety
/// The text is valid during `'a`.
unsafe fn folder<'a>(proc: Text) -> &'a Path {
    // SAFETY: guaranteed by the caller
    match unsafe { proc.get() } {
        [] => Path::new(PROC),
        folder => to_path(folder),
    }
}

/// # Safety
/// `add` accepts `out`.
unsafe fn give(ids: Vec<i32>, out: *mut c_void, add: AddProcess) {
    for id in ids {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, id) };
    }
}

/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_process_tree(proc: Text, root: i32, out: *mut c_void, add: AddProcess) {
    // SAFETY: guaranteed by the caller
    unsafe { give(tree(folder(proc), root), out, add) }
}

/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_processes_matching(
    proc: Text,
    own: i32,
    command: Text,
    launch: Text,
    out: *mut c_void,
    add: AddProcess,
) {
    // SAFETY: guaranteed by the caller
    let (command, launch) = unsafe { (command.get(), launch.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { give(matching(folder(proc), own, command, launch), out, add) }
}

/// # Safety
/// The text and the list are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_processes_of_game(
    proc: Text,
    programs: List<i32>,
    out: *mut c_void,
    add: AddProcess,
) {
    // SAFETY: guaranteed by the caller
    unsafe { give(game(folder(proc), programs.get()), out, add) }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_process_is_running(proc: Text, id: i32) -> bool {
    // SAFETY: guaranteed by the caller
    is_running(unsafe { folder(proc) }, id)
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_process_name(proc: Text, id: i32, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&name(folder(proc), id)) }
}
