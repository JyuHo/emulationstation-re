//! The command of an emulator as one POSIX shell line.

use crate::text::{sink, Append, Text, Texts};
use es_launch::command::shell_line;
use es_utils::text::shell_quote;
use std::collections::BTreeMap;
use std::ffi::c_void;

/// `EsLauncherVariable`.
#[repr(C)]
pub struct Variable {
    name: Text,
    value: Text,
}

/// `EsLauncherCommand`.
#[repr(C)]
pub struct LauncherCommand {
    arguments: Texts,
    before: *const Texts,
    before_count: usize,
    environment: *const Variable,
    environment_count: usize,
    folder: Text,
}

/// # Safety
/// The lists and texts are valid during `'a`.
unsafe fn before_steps(command: &LauncherCommand) -> Vec<Vec<Vec<u8>>> {
    if command.before_count == 0 {
        return Vec::new();
    }
    // SAFETY: guaranteed by the caller: there are `before_count` lists
    let steps = unsafe { std::slice::from_raw_parts(command.before, command.before_count) };
    steps
        .iter()
        .map(|step| {
            // SAFETY: guaranteed by the caller
            let words = unsafe { step.get() };
            words.into_iter().map(<[u8]>::to_vec).collect()
        })
        .collect()
}

/// # Safety
/// The environment items and their texts are valid during `'a`.
unsafe fn environment(environment: *const Variable, count: usize) -> BTreeMap<Vec<u8>, Vec<u8>> {
    if count == 0 {
        return BTreeMap::new();
    }
    // SAFETY: guaranteed by the caller: there are `count` variables
    let variables = unsafe { std::slice::from_raw_parts(environment, count) };
    variables
        .iter()
        .map(|variable| {
            // SAFETY: guaranteed by the caller
            let (name, value) = unsafe { (variable.name.get(), variable.value.get()) };
            (name.to_vec(), value.to_vec())
        })
        .collect()
}

/// One word, single-quoted for a POSIX shell.
///
/// # Safety
/// The word is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_launcher_shell_quote(word: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe {
        shell_quote(word.get(), sink(out, append));
    }
}

/// The command as one POSIX shell line.
///
/// # Safety
/// The command's lists and texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_launcher_shell_line(
    command: &LauncherCommand,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let arguments: Vec<Vec<u8>> = unsafe { command.arguments.get() }
        .into_iter()
        .map(<[u8]>::to_vec)
        .collect();
    // SAFETY: guaranteed by the caller
    let before = unsafe { before_steps(command) };
    // SAFETY: guaranteed by the caller
    let environment = unsafe { environment(command.environment, command.environment_count) };
    // SAFETY: guaranteed by the caller
    let folder = unsafe { command.folder.get() };
    let line = shell_line(&environment, &arguments, &before, folder);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&line) };
}
