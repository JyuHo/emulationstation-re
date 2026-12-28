//! What the fonts ask of the rest of ES: the library that reads them, the graphics card, and the pictures of the theme.

use crate::frame_probe::Vertex;
use crate::geometry::Transform;
use std::ffi::c_void;

/// A letter that a font has drawn.
#[derive(Clone, Debug, Default)]
pub struct Drawn {
    pub size: (i32, i32),
    /// From where it is written to its left and to its top
    pub bearing: [f32; 2],
    pub advance: f32,
    /// One byte for each pixel
    pub pixels: Vec<u8>,
}

/// A letter of a text whose letters are joined. `index` is its number in the font.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Joined {
    pub index: u32,
    pub advance: f32,
    pub offset: [f32; 2],
}

/// A font that is open, in one size.
pub trait Face {
    /// The number of a letter in this font, or 0.
    fn index(&self, letter: u32) -> u32;
    fn draw(&self, index: u32) -> Option<Drawn>;
    /// The space between two letters, that is added.
    fn kerning(&self, before: u32, index: u32) -> f32;
    /// The letters of a line that is read from the right, in the order they are drawn. None if it cannot be done.
    fn join(&self, line: &[u8]) -> Option<Vec<Joined>>;
}

/// How letters are drawn.
#[derive(Clone, Copy, Debug)]
pub enum Look {
    Plain,
    /// With a shader of C++ (`Renderer::ShaderInfo`)
    Shader(*const c_void),
    /// What is around the letters, in this width and color
    Outline(i32, u32),
}

pub trait Host {
    type Face: Face;
    /// A picture that the theme has for a letter
    type Picture;

    /// `file` stays valid as long as the font is open.
    fn open(&self, file: &[u8], size: i32) -> Option<Self::Face>;
    /// Whether it can join the letters.
    fn can_join(&self) -> bool;
    /// The letters of a text in the order they are drawn, if the language of ES is read from the right.
    fn turn_from_right(&self, text: &[u8]) -> Option<Vec<u8>>;

    /// The content of a file, that can be one of ES (`:/`). Empty if there is none.
    fn read(&self, path: &[u8]) -> Vec<u8>;
    fn has_file(&self, path: &[u8]) -> bool;
    /// The folders of the files of ES, from the first one that is looked at.
    fn folders(&self) -> Vec<Vec<u8>>;
    /// The picture, and the size in its file.
    fn picture(&self, path: &[u8]) -> Option<(Self::Picture, (f32, f32))>;
    fn screen_width(&self) -> i32;
    /// `TextSubpixel`: the texts can be between two pixels
    fn is_between_pixels(&self) -> bool;
    fn error(&self, text: &str);

    /// A picture for letters. Returns 0 if there is not enough memory.
    fn create(&self, side: i32) -> u32;
    fn update(&self, id: u32, place: (i32, i32), size: (i32, i32), pixels: &[u8]);
    fn destroy(&self, id: u32);
    fn bind(&self, id: u32);
    fn set_matrix(&self, matrix: &Transform);
    /// `is_changed`: they are not the same as the last time.
    fn draw(&self, letters: &mut [Vertex], look: Look, is_changed: bool);
    fn draw_picture(&self, picture: &Self::Picture, corners: &mut [Vertex; 4]);
}
