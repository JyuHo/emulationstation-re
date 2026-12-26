//! The place that a text takes on the screen. The fonts stay in C++, that gives the size of each letter.

use crate::text::{sink, Append, Text};
use es_utils::text_layout::{self, Font, Size, Spacing};
use std::ffi::c_void;

/// `EsFont` of `es_rust.h`.
#[repr(C)]
pub struct FontData {
    font: *mut c_void,
    advance: unsafe extern "C" fn(font: *mut c_void, letter: u32, advance: &mut f32) -> bool,
    is_picture: unsafe extern "C" fn(font: *mut c_void, letter: u32) -> bool,
    letters: f32,
    line: f32,
}

/// `EsTextSize` of `es_rust.h`.
#[repr(C)]
pub struct SizeData {
    width: f32,
    height: f32,
}

impl From<Size> for SizeData {
    fn from(size: Size) -> Self {
        Self {
            width: size.width,
            height: size.height,
        }
    }
}

impl FontData {
    pub fn spacing(&self) -> Spacing {
        Spacing {
            letters: self.letters,
            line: self.line,
        }
    }
}

/// A font of C++ that is valid, for the time of a call.
pub struct Valid<'a>(&'a FontData);

impl<'a> Valid<'a> {
    /// # Safety
    /// The functions accept `font` during `'a`.
    pub unsafe fn new(font: &'a FontData) -> Self {
        Self(font)
    }
}

impl Font for Valid<'_> {
    fn advance(&mut self, letter: u32) -> Option<f32> {
        let mut advance = 0.0;
        // SAFETY: guaranteed by `new`
        unsafe { (self.0.advance)(self.0.font, letter, &mut advance) }.then_some(advance)
    }

    fn is_picture(&mut self, letter: u32) -> bool {
        // SAFETY: guaranteed by `new`
        unsafe { (self.0.is_picture)(self.0.font, letter) }
    }
}

/// # Safety
/// The text and the font are valid.
#[no_mangle]
pub unsafe extern "C" fn es_text_size(text: Text, font: &FontData) -> SizeData {
    // SAFETY: guaranteed by the caller
    let (text, mut valid) = unsafe { (text.get(), Valid::new(font)) };
    text_layout::size(text, font.spacing(), &mut valid).into()
}

/// Gives where the text goes on after each tab of a line.
///
/// # Safety
/// The text and the font are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_text_tab_stops(
    text: Text,
    start: f32,
    gap: f32,
    font: &FontData,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, stop: f32),
) {
    // SAFETY: guaranteed by the caller
    let (text, mut valid) = unsafe { (text.get(), Valid::new(font)) };
    for stop in text_layout::tab_stops(text, start, gap, font.spacing(), &mut valid) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, stop) }
    }
}

/// Gives the text with a new line wherever it has to be cut.
///
/// # Safety
/// The text and the font are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_text_wrap(
    text: Text,
    max_width: f32,
    font: &FontData,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (text, mut valid, mut out) = unsafe { (text.get(), Valid::new(font), sink(out, append)) };
    out(&text_layout::wrap(
        text,
        max_width,
        font.letters,
        &mut valid,
    ));
}

/// Where a cursor of the text is, once its lines are cut.
///
/// # Safety
/// The text and the font are valid.
#[no_mangle]
pub unsafe extern "C" fn es_text_cursor_place(
    text: Text,
    cursor: usize,
    max_width: f32,
    font: &FontData,
) -> SizeData {
    // SAFETY: guaranteed by the caller
    let (text, mut valid) = unsafe { (text.get(), Valid::new(font)) };
    text_layout::cursor_place(text, cursor, max_width, font.spacing(), &mut valid).into()
}

#[no_mangle]
pub extern "C" fn es_code_is_arabic(letter: u32) -> bool {
    text_layout::is_arabic(letter)
}

/// Whether the letters of the text are to be joined, as in Arabic.
///
/// # Safety
/// The text is valid, and `is_picture` accepts `font`.
#[no_mangle]
pub unsafe extern "C" fn es_text_is_joined(
    text: Text,
    font: *mut c_void,
    is_picture: unsafe extern "C" fn(font: *mut c_void, letter: u32) -> bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    text_layout::is_joined(unsafe { text.get() }, |letter| unsafe {
        is_picture(font, letter)
    })
}
