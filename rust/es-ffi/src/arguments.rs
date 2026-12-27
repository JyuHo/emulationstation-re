//! The command line of ES.

use crate::text::{sink, Append, Text, Texts};
use es_utils::arguments::{self, Outcome, Target};
use std::ffi::c_void;

/// `EsArgument` of `es_rust_arguments.h`.
#[repr(C)]
pub struct Argument {
    name: Text,
    text: Text,
    number: i32,
    target: Target,
}

/// The folder after `--home`, or an empty text.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_arguments_home(arguments: Texts) -> Text {
    // SAFETY: guaranteed by the caller
    let arguments = unsafe { arguments.get() };
    arguments::home(&arguments).unwrap_or_default().into()
}

/// Gives each change to `change`, and what is wrong to `wrong`.
///
/// # Safety
/// The texts are valid, `change` and `wrong` take `out`.
#[no_mangle]
pub unsafe extern "C" fn es_arguments_read(
    arguments: Texts,
    out: *mut c_void,
    change: unsafe extern "C" fn(out: *mut c_void, argument: &Argument),
    error: *mut c_void,
    append: Append,
) -> Outcome {
    // SAFETY: guaranteed by the caller
    let arguments = unsafe { arguments.get() };
    let mut wrong = Vec::new();
    let outcome = arguments::read(
        &arguments,
        |argument| {
            let argument = Argument {
                name: argument.name.as_bytes().into(),
                text: argument.text.into(),
                number: argument.number,
                target: argument.target,
            };
            // SAFETY: guaranteed by the caller
            unsafe { change(out, &argument) };
        },
        &mut wrong,
    );
    // SAFETY: guaranteed by the caller
    unsafe { sink(error, append)(&wrong) };
    outcome
}
