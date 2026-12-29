//! Other programs, started without a shell.

use crate::text::{sink, Append, Text, Texts};
use es_utils::os::OsStrExt;
use es_utils::program;
use std::ffi::{c_void, OsStr};
use std::path::Path;

/// Whether the program is in `$PATH`.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_program_exists(name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    program::find(Path::new(OsStr::from_bytes(unsafe { name.get() }))).is_some()
}

/// Runs a program and waits for it. Gives the lines it prints, with its errors if `has_errors`.
/// Returns its exit code, or -1.
///
/// # Safety
/// The arguments are valid, the first is the program, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_program_run(
    arguments: Texts,
    has_errors: bool,
    out: *mut c_void,
    add: Append,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let (arguments, mut add) = unsafe { (arguments.get(), sink(out, add)) };
    let mut arguments = arguments
        .iter()
        .map(|argument| OsStr::from_bytes(argument).to_os_string());
    let Some(name) = arguments.next() else {
        return -1;
    };
    let arguments: Vec<_> = arguments.collect();
    program::run(name.as_ref(), &arguments, has_errors, |line| add(line)).unwrap_or(-1)
}
