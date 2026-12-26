//! Puts the letters on the screen. The fonts and the drawing stay in C++.

use crate::list::List;
use crate::text::{sink, Append, Text};
use crate::text_layout::{FontData, Valid};
use es_utils::frame_probe::Vertex;
use es_utils::geometry::Rect;
use es_utils::glyphs::{self, Atlas, Glyph};
use es_utils::text_drawing::{self, Alignment, Canvas, Style};
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn es_atlas_side(font_size: i32, width: i32, height: i32) -> i32 {
    Atlas::side(font_size, (width, height))
}

/// Finds the place of a letter. Returns false if the atlas is full.
#[no_mangle]
pub extern "C" fn es_atlas_place(
    atlas: &mut Atlas,
    width: i32,
    height: i32,
    x: &mut i32,
    y: &mut i32,
) -> bool {
    let place = atlas.place((width, height));
    if let Some(place) = place {
        (*x, *y) = place;
    }
    place.is_some()
}

#[no_mangle]
pub extern "C" fn es_glyph_corners(
    glyph: &Glyph,
    left: f32,
    top: f32,
    color: u32,
    is_rounded: bool,
    out: &mut [Vertex; 6],
) {
    *out = glyphs::corners(glyph, left, top, color, is_rounded);
}

/// Copies the letters to `out`, with a color that goes from `top` to `bottom`.
///
/// # Safety
/// The list is valid, and `out` has room for as many corners.
#[no_mangle]
pub unsafe extern "C" fn es_glyphs_gradient(
    letters: List<Vertex>,
    top: u32,
    bottom: u32,
    out: *mut Vertex,
) {
    // SAFETY: guaranteed by the caller
    let letters = unsafe { letters.get() };
    if letters.is_empty() {
        return;
    }
    // SAFETY: guaranteed by the caller
    let out = unsafe { std::slice::from_raw_parts_mut(out, letters.len()) };
    out.copy_from_slice(letters);
    glyphs::gradient(out, top, bottom);
}

/// `EsTextStyle` of `es_rust_render.h`.
#[repr(C)]
pub struct StyleData {
    place: [f32; 2],
    width: f32,
    top: f32,
    column_gap: f32,
    color: u32,
    alignment: Alignment,
}

/// `EsCanvas` of `es_rust_render.h`.
#[repr(C)]
pub struct CanvasData {
    canvas: *mut c_void,
    glyph: unsafe extern "C" fn(
        canvas: *mut c_void,
        letter: u32,
        follows: bool,
        glyph: &mut Glyph,
        kerning: &mut f32,
    ) -> bool,
    picture: unsafe extern "C" fn(canvas: *mut c_void, letter: u32, size: &mut [f32; 2]) -> bool,
    line_width: unsafe extern "C" fn(canvas: *mut c_void, line: Text) -> f32,
    add_letter: unsafe extern "C" fn(canvas: *mut c_void, corners: &[Vertex; 6]),
    add_picture: unsafe extern "C" fn(canvas: *mut c_void, area: Rect),
}

/// A canvas of C++ that is valid, for the time of a call.
struct ValidCanvas<'a>(&'a CanvasData);

// SAFETY, for all: guaranteed by `es_text_draw`
impl Canvas for ValidCanvas<'_> {
    fn glyph(&mut self, letter: u32, follows: bool) -> Option<(Glyph, f32)> {
        let (mut glyph, mut kerning) = (Glyph::default(), 0.0);
        // SAFETY: see above
        unsafe { (self.0.glyph)(self.0.canvas, letter, follows, &mut glyph, &mut kerning) }
            .then_some((glyph, kerning))
    }

    fn picture(&mut self, letter: u32) -> Option<(f32, f32)> {
        let mut size = [0.0; 2];
        // SAFETY: see above
        unsafe { (self.0.picture)(self.0.canvas, letter, &mut size) }.then_some(size.into())
    }

    fn line_width(&mut self, line: &[u8]) -> f32 {
        // SAFETY: see above
        unsafe { (self.0.line_width)(self.0.canvas, line.into()) }
    }

    fn add_letter(&mut self, corners: &[Vertex; 6]) {
        // SAFETY: see above
        unsafe { (self.0.add_letter)(self.0.canvas, corners) }
    }

    fn add_picture(&mut self, area: Rect) {
        // SAFETY: see above
        unsafe { (self.0.add_picture)(self.0.canvas, area) }
    }
}

/// Gives the letters and the pictures of a text to the canvas, at their place.
///
/// # Safety
/// The text and the font are valid, and the functions of the canvas accept it.
#[no_mangle]
pub unsafe extern "C" fn es_text_draw(
    text: Text,
    style: &StyleData,
    font: &FontData,
    canvas: &CanvasData,
) {
    let style = Style {
        place: style.place,
        width: style.width,
        alignment: style.alignment,
        top: style.top,
        column_gap: style.column_gap,
        color: style.color,
        spacing: font.spacing(),
    };
    // SAFETY: guaranteed by the caller
    let (text, mut font) = unsafe { (text.get(), Valid::new(font)) };
    text_drawing::draw(text, &style, &mut font, &mut ValidCanvas(canvas));
}

/// Puts the letters that are read from the right in the order in which they are drawn.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_text_from_right(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text_drawing::from_right(text.get())) };
}
