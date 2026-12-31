//! Expressions and colors of the themes. The variables and the functions of the expressions stay in C++.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::color;
use es_utils::expression::{self, methods::Services, Host, Value};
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

/// What the expressions ask of C++: the disk, the time zone, the clock and the translations.
#[repr(C)]
pub struct MethodHost {
    exists: unsafe extern "C" fn(Text) -> bool,
    is_directory: unsafe extern "C" fn(Text) -> bool,
    file_size: unsafe extern "C" fn(Text) -> u64,
    size_text: unsafe extern "C" fn(u64, bool, *mut c_void, Append),
    translate: unsafe extern "C" fn(Text, *mut c_void, Append),
    parse_time: unsafe extern "C" fn(Text, Text) -> i64,
    format_time: unsafe extern "C" fn(i64, Text, *mut c_void, Append),
    elapsed_since: unsafe extern "C" fn(i64, *mut c_void, Append),
    system_date_format: unsafe extern "C" fn(*mut c_void, Append),
    seconds_to_string: unsafe extern "C" fn(i64, bool, *mut c_void, Append),
    format_float: unsafe extern "C" fn(f32, *mut c_void, Append),
    clock_mode_12: bool,
}

struct CppServices<'a> {
    host: &'a MethodHost,
}

fn collect_time(callback: unsafe extern "C" fn(i64, *mut c_void, Append), time: i64) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: `append_to_vec` accepts a vector as `out`
    unsafe { callback(time, (&raw mut out).cast(), append_to_vec) };
    out
}

impl Services for CppServices<'_> {
    fn exists(&self, path: &[u8]) -> bool {
        // SAFETY: the text lives during the call
        unsafe { (self.host.exists)(path.into()) }
    }

    fn is_directory(&self, path: &[u8]) -> bool {
        // SAFETY: the text lives during the call
        unsafe { (self.host.is_directory)(path.into()) }
    }

    fn file_size(&self, path: &[u8]) -> u64 {
        // SAFETY: the text lives during the call
        unsafe { (self.host.file_size)(path.into()) }
    }

    fn size_text(&self, size: u64, mega: bool) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: `append_to_vec` accepts a vector as `out`
        unsafe { (self.host.size_text)(size, mega, (&raw mut out).cast(), append_to_vec) };
        out
    }

    fn translate(&self, text: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: `append_to_vec` accepts a vector as `out`
        unsafe { (self.host.translate)(text.into(), (&raw mut out).cast(), append_to_vec) };
        out
    }

    fn parse_time(&self, text: &[u8], format: &[u8]) -> i64 {
        // SAFETY: the texts live during the call
        unsafe { (self.host.parse_time)(text.into(), format.into()) }
    }

    fn format_time(&self, time: i64, format: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: `append_to_vec` accepts a vector as `out`
        unsafe {
            (self.host.format_time)(time, format.into(), (&raw mut out).cast(), append_to_vec)
        };
        out
    }

    fn elapsed_since(&self, time: i64) -> Vec<u8> {
        collect_time(self.host.elapsed_since, time)
    }

    fn system_date_format(&self) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: `append_to_vec` accepts a vector as `out`
        unsafe { (self.host.system_date_format)((&raw mut out).cast(), append_to_vec) };
        out
    }

    fn seconds_to_string(&self, seconds: i64, as_time: bool) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: `append_to_vec` accepts a vector as `out`
        unsafe {
            (self.host.seconds_to_string)(seconds, as_time, (&raw mut out).cast(), append_to_vec)
        };
        out
    }

    fn format_float(&self, value: f32) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: `append_to_vec` accepts a vector as `out`
        unsafe { (self.host.format_float)(value, (&raw mut out).cast(), append_to_vec) };
        out
    }

    fn clock_mode_12(&self) -> bool {
        self.host.clock_mode_12
    }
}

/// False if there is no such function. Texts are in quotes, in the arguments and in the result.
///
/// # Safety
/// The texts and host are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_expression_call_method(
    name: Text,
    arguments: *const Text,
    count: usize,
    host: &MethodHost,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    let arguments = if count == 0 {
        &[]
    } else {
        // SAFETY: the caller gives `count` arguments
        unsafe { std::slice::from_raw_parts(arguments, count) }
    };
    let mut args = Vec::with_capacity(arguments.len());
    for argument in arguments {
        // SAFETY: guaranteed by the caller
        args.push(unsafe { argument.get() });
    }
    let services = CppServices { host };
    match expression::methods::call(name, &args, &services) {
        Some(result) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(&result) }
            true
        }
        None => false,
    }
}
