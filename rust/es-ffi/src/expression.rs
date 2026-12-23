//! Expressions and colors of the themes. The variables and the functions of the expressions stay in C++.

use crate::text::{sink, Append, Text};
use es_utils::color;
use es_utils::expression::{self, Host, Value};
use std::borrow::Cow;
use std::ffi::c_void;

const NUMBER: u32 = 2;
const TEXT: u32 = 4;

/// `kind` has the bits of what the value holds, like `MathExpr::ValueType`.
#[repr(C)]
pub struct EsValue {
    kind: u32,
    number: f64,
    text: Text,
}

/// The functions `EsExpressionHost` of `es_rust.h` asks for.
#[repr(C)]
pub struct EsHost {
    context: *mut c_void,
    /// None if there are no variables. The text of the value is copied before anything else is asked.
    variable: Option<unsafe extern "C" fn(*mut c_void, Text, *mut EsValue) -> bool>,
    call: unsafe extern "C" fn(*mut c_void, Text, *const Text, usize, *mut c_void, Append) -> bool,
}

/// # Safety
/// `out` is a `Vec<u8>`, and `data` points to `length` bytes.
unsafe extern "C" fn append_to_vec(out: *mut c_void, data: *const u8, length: usize) {
    // SAFETY: guaranteed by the caller
    unsafe { (*out.cast::<Vec<u8>>()).extend(crate::bytes(data, length)) }
}

impl Host for EsHost {
    fn has_variables(&self) -> bool {
        self.variable.is_some()
    }

    fn variable(&self, name: &[u8]) -> Option<Value> {
        let mut value = EsValue {
            kind: 0,
            number: 0.0,
            text: b""[..].into(),
        };
        // SAFETY: C++ fills the value, whose text is valid until the next call
        unsafe {
            self.variable?(self.context, name.into(), &mut value).then(|| Value {
                number: (value.kind & NUMBER != 0).then_some(value.number),
                text: (value.kind & TEXT != 0).then(|| value.text.get().to_vec()),
            })
        }
    }

    fn call(&self, name: &[u8], arguments: &[Cow<[u8]>]) -> Option<Vec<u8>> {
        let arguments: Vec<Text> = arguments.iter().map(|text| (&**text).into()).collect();
        let mut result: Vec<u8> = Vec::new();
        // SAFETY: the texts live until the end of the call, and `append_to_vec` receives a Vec
        let found = unsafe {
            (self.call)(
                self.context,
                name.into(),
                arguments.as_ptr(),
                arguments.len(),
                (&raw mut result).cast(),
                append_to_vec,
            )
        };
        found.then_some(result)
    }
}

/// Gives the kind and the number in `value`, and the text through `append`. If there is an error, it
/// returns false and the text says why.
///
/// # Safety
/// The text and the host are valid, `value` can be written, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_expression_evaluate(
    text: Text,
    as_color: bool,
    host: *const EsHost,
    value: *mut EsValue,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (result, mut out) = unsafe {
        let result = expression::evaluate(text.get(), as_color, &*host);
        (result, sink(out, append))
    };
    match result {
        Ok(result) => {
            let kind =
                result.number.map_or(0, |_| NUMBER) | result.text.as_ref().map_or(0, |_| TEXT);
            // SAFETY: guaranteed by the caller
            unsafe {
                (*value).kind = kind;
                (*value).number = result.number.unwrap_or_default();
            }
            out(&result.text.unwrap_or_default());
            true
        }
        Err(error) => {
            out(&error);
            false
        }
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_color_is_valid(text: Text) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { color::is_color(text.get()) }
}

/// False if the length of the text is wrong: the color is then 0.
///
/// # Safety
/// The text is valid, and `color` can be written.
#[no_mangle]
pub unsafe extern "C" fn es_color_parse(text: Text, color: *mut u32) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe {
        let parsed = color::parse(text.get());
        *color = parsed.unwrap_or_default();
        parsed.is_some()
    }
}
