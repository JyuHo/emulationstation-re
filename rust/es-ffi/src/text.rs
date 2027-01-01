//! Text functions. C++ gives its strings as a pointer and a length, and receives the results through
//! a function that adds them to its own string or list.

use crate::bytes;
use es_utils::{case, text};
use std::ffi::c_void;

/// A text of C++, borrowed for the time of the call.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Text {
    data: *const u8,
    length: usize,
}

impl Text {
    /// # Safety
    /// The text must be valid during `'a`: C++ builds it from a string that outlives the call.
    pub unsafe fn get<'a>(self) -> &'a [u8] {
        // SAFETY: guaranteed by the caller
        unsafe { bytes(self.data, self.length) }
    }
}

/// The part of a text given by C++, to give back to it.
impl From<&[u8]> for Text {
    fn from(text: &[u8]) -> Self {
        Text {
            data: text.as_ptr(),
            length: text.len(),
        }
    }
}

/// A small `enum class` that C++ gives by value.
///
/// Rust expects the caller to clear the register above the 8 bits of the enum. GCC 14 does not do it for an
/// `enum class` (it does for the integers), and a `match` then reads far out of its table. Only the bits of the enum
/// are read from a struct. Every function of `es-ffi` that receives such an enum must take it in this way.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct ByValue<T>(pub T);

/// A list of texts of C++, borrowed for the time of the call.
#[repr(C)]
pub struct Texts {
    items: *const Text,
    count: usize,
}

impl Texts {
    /// # Safety
    /// The list has `count` texts, valid during `'a`.
    pub unsafe fn get<'a>(&self) -> Vec<&'a [u8]> {
        if self.count == 0 {
            return Vec::new();
        }
        // SAFETY: guaranteed by the caller
        let items = unsafe { std::slice::from_raw_parts(self.items, self.count) };
        // SAFETY: guaranteed by the caller
        items.iter().map(|item| unsafe { item.get() }).collect()
    }
}

/// To give the texts to C++, for the time of a call.
impl From<&[Text]> for Texts {
    fn from(items: &[Text]) -> Self {
        Self {
            items: items.as_ptr(),
            count: items.len(),
        }
    }
}

pub type Append = unsafe extern "C" fn(out: *mut c_void, data: *const u8, length: usize);

/// An `Append` for what C++ gives back.
///
/// # Safety
/// `out` is a `Vec<u8>`, and `data` points to `length` bytes.
pub unsafe extern "C" fn append_to_vec(out: *mut c_void, data: *const u8, length: usize) {
    // SAFETY: guaranteed by the caller
    unsafe { (*out.cast::<Vec<u8>>()).extend(bytes(data, length)) }
}

/// # Safety
/// `append` must accept `out` for as long as the result is used.
pub unsafe fn sink(out: *mut c_void, append: Append) -> impl FnMut(&[u8]) {
    move |piece| {
        // SAFETY: guaranteed by the caller of `sink`; `append` copies the piece
        unsafe { append(out, piece.as_ptr(), piece.len()) }
    }
}

/// # Safety
/// `data` points to `length` bytes that nothing else uses during `'a`.
unsafe fn bytes_mut<'a>(data: *mut u8, length: usize) -> &'a mut [u8] {
    if length == 0 {
        return &mut [];
    }
    // SAFETY: guaranteed by the caller
    unsafe { std::slice::from_raw_parts_mut(data, length) }
}

/// # Safety
/// `data` points to `length` bytes.
#[no_mangle]
pub unsafe extern "C" fn es_text_lower(data: *mut u8, length: usize) -> usize {
    // SAFETY: guaranteed by the caller
    case::make_lower(unsafe { bytes_mut(data, length) })
}

/// # Safety
/// `data` points to `length` bytes.
#[no_mangle]
pub unsafe extern "C" fn es_text_upper(data: *mut u8, length: usize) -> usize {
    // SAFETY: guaranteed by the caller
    case::make_upper(unsafe { bytes_mut(data, length) })
}

#[no_mangle]
pub extern "C" fn es_code_lower(code: u32) -> u32 {
    case::lower_code(code)
}

#[no_mangle]
pub extern "C" fn es_code_upper(code: u32) -> u32 {
    case::upper_code(code)
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_text_starts_with(text: Text, start: Text) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { text::starts_with(text.get(), start.get()) }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_text_ends_with(text: Text, end: Text) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { text.get().ends_with(end.get()) }
}

/// # Safety
/// The text is valid. The result points into it.
#[no_mangle]
pub unsafe extern "C" fn es_text_trim(text: Text) -> Text {
    // SAFETY: guaranteed by the caller
    text::trim(unsafe { text.get() }).into()
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_text_replace(
    text: Text,
    what: Text,
    with: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe {
        let with = text::until_zero(with.get());
        text::replace(text.get(), what.get(), with, sink(out, append));
    }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_text_shell_quote(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { text::shell_quote(text.get(), sink(out, append)) }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_text_shell_escape(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { text::shell_escape(text.get(), sink(out, append)) }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_text_remove_parenthesis(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text::remove_parenthesis(text.get())) }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_text_remove_html_tags(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text::remove_html_tags(text.get())) }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_text_split(
    text: Text,
    separator: u8,
    skip_empty: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { text::split(text.get(), separator, skip_empty, sink(out, append)) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_text_split_any(
    text: Text,
    separators: Text,
    skip_empty: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { text::split_any(text.get(), separators.get(), skip_empty, sink(out, append)) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_text_extract(
    text: Text,
    open: Text,
    close: Text,
    keep: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe {
        let (open, close) = (open.get(), close.get());
        if !close.is_empty() {
            text::extract(text.get(), open, close, keep, sink(out, append));
        }
    }
}
