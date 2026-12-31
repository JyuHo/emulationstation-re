//! The commands that the scripts of the events run.

use crate::text::{sink, Append, Text};
use es_utils::scripting;
use std::ffi::c_void;

/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_script_command(
    script: Text,
    event: Text,
    arg1: Text,
    arg2: Text,
    arg3: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (script, event, arg1, arg2, arg3, mut out) = unsafe {
        (
            script.get(),
            event.get(),
            arg1.get(),
            arg2.get(),
            arg3.get(),
            sink(out, append),
        )
    };
    out(&scripting::command(script, event, &[arg1, arg2, arg3]));
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_script_supported(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    scripting::is_supported(unsafe { path.get() })
}
