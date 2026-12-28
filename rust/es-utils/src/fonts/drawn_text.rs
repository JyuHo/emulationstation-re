//! A text that is written once, and drawn many times.

use super::api::{Host, Look};
use super::font::picture_color;
use super::library::Library;
use crate::frame_probe::Vertex;
use crate::geometry::Transform;
use crate::glyphs::{gradient, PADDING};
use crate::text_layout::Size;
use std::cell::Cell;
use std::ffi::c_void;
use std::rc::Rc;

pub(super) type Picture<H> = (<H as Host>::Picture, [Vertex; 4]);

/// The letters of one page: the number of the page on the card, and 6 corners for each letter.
type Letters = (Rc<Cell<u32>>, Vec<Vertex>);

pub struct DrawnText<H: Host> {
    library: Rc<Library<H>>,
    letters: Vec<Letters>,
    pictures: Vec<Picture<H>>,
    pub size: Size,
}

/// What is drawn behind the letters: around them, or their shadow if it is moved.
#[derive(Clone, Copy)]
pub struct Glow {
    pub size: u32,
    pub color: u32,
    pub offset: [f32; 2],
    /// The one of the text
    pub opacity: u8,
}

impl<H: Host> DrawnText<H> {
    pub(super) fn new(
        library: &Rc<Library<H>>,
        letters: Vec<Letters>,
        pictures: Vec<Picture<H>>,
        size: Size,
    ) -> Self {
        Self {
            library: Rc::clone(library),
            letters,
            pictures,
            size,
        }
    }

    /// `in_brackets` is the color of what is in brackets, if it has its own.
    pub fn set_color(&mut self, color: u32, in_brackets: Option<u32>) {
        let in_brackets = in_brackets.unwrap_or(color).swap_bytes();
        let color_of_picture = picture_color(color);
        let color = color.swap_bytes();
        for corner in self.letters.iter_mut().flat_map(|(_, letters)| letters) {
            let is_plain = corner.saturation != 0.0;
            corner.color = if is_plain { color } else { in_brackets };
        }
        for corner in self.pictures.iter_mut().flat_map(|(_, corners)| corners) {
            corner.color = color_of_picture;
        }
    }

    /// Draws the pages that are on the card.
    fn draw_pages(&mut self, look: Look, is_changed: bool) {
        let host = &self.library.host;
        let mut bound = 0;
        for (page, letters) in &mut self.letters {
            let id = page.get();
            if id == 0 {
                continue;
            }
            if bound != id {
                bound = id;
                host.bind(id);
            }
            host.draw(letters, look, is_changed);
        }
    }

    /// `shader` is a `Renderer::ShaderInfo`, or null. `is_changed`: the text is not the one of the last drawing, and has
    /// its pictures.
    pub fn draw(&mut self, shader: *const c_void, is_changed: bool) {
        let look = if shader.is_null() {
            Look::Plain
        } else {
            Look::Shader(shader)
        };
        self.draw_pages(look, is_changed || self.letters.len() > 1);
        if is_changed {
            for (picture, corners) in &mut self.pictures {
                self.library.host.draw_picture(picture, corners);
            }
        }
    }

    /// Draws the text at its place, after what is behind it.
    pub fn draw_at(&mut self, matrix: &Transform, glow: &Glow, shader: *const c_void) {
        let is_rounded = !self.library.host.is_between_pixels();
        let place = |offset: [f32; 2]| {
            let mut matrix = *matrix;
            if offset != [0.0, 0.0] {
                matrix.translate([offset[0], offset[1], 0.0]);
            }
            if is_rounded {
                matrix.round();
            }
            matrix
        };
        if glow.color & 0xFF != 0 && glow.size > 0 {
            // A shadow is the same letters in another place: in their page, it would show the next letters
            let is_shadow = glow.offset != [0.0, 0.0];
            let largest = u32::try_from(PADDING).unwrap_or(0);
            let width = if is_shadow { 0 } else { glow.size.min(largest) };
            let opacity = (glow.color & 0xFF) as f32 * (f32::from(glow.opacity) / 255.0);
            let color = (glow.color & 0xFFFF_FF00) | u32::from(opacity as u8);
            self.library.host.set_matrix(&place(glow.offset));
            let width = i32::try_from(width).unwrap_or(0);
            self.draw_pages(Look::Outline(width, color), true);
        }
        self.library.host.set_matrix(&place([0.0, 0.0]));
        self.draw(shader, true);
    }

    /// Draws the letters with a color that goes from `top` to `bottom`.
    pub fn draw_gradient(&self, top: u32, bottom: u32) {
        let host = &self.library.host;
        for (page, letters) in &self.letters {
            if page.get() != 0 {
                let mut letters = letters.clone();
                gradient(&mut letters, top, bottom);
                host.bind(page.get());
                host.draw(&mut letters, Look::Plain, true);
            }
        }
    }
}
