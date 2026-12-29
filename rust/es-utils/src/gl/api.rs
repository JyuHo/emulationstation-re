//! What the drawing asks of the driver, and of the rest of ES.

use crate::quads::Corner;

/// The names of OpenGL that are used, and their numbers.
#[rustfmt::skip]
pub mod name {
    pub const NO_ERROR: u32 = 0;
    pub const ZERO: u32 = 0;
    pub const ONE: u32 = 1;
    pub const SRC_COLOR: u32 = 0x0300;
    pub const ONE_MINUS_SRC_COLOR: u32 = 0x0301;
    pub const SRC_ALPHA: u32 = 0x0302;
    pub const ONE_MINUS_SRC_ALPHA: u32 = 0x0303;
    pub const DST_ALPHA: u32 = 0x0304;
    pub const ONE_MINUS_DST_ALPHA: u32 = 0x0305;
    pub const DST_COLOR: u32 = 0x0306;
    pub const ONE_MINUS_DST_COLOR: u32 = 0x0307;

    pub const LINES: u32 = 1;
    pub const TRIANGLES: u32 = 4;
    pub const TRIANGLE_STRIP: u32 = 5;
    pub const TRIANGLE_FAN: u32 = 6;

    pub const BLEND: u32 = 0x0BE2;
    pub const SCISSOR_TEST: u32 = 0x0C11;
    pub const STENCIL_TEST: u32 = 0x0B90;
    pub const STENCIL_BUFFER_BIT: u32 = 0x0400;
    pub const COLOR_BUFFER_BIT: u32 = 0x4000;
    pub const EQUAL: u32 = 0x0202;
    pub const NOTEQUAL: u32 = 0x0205;
    pub const ALWAYS: u32 = 0x0207;
    pub const KEEP: u32 = 0x1E00;
    pub const REPLACE: u32 = 0x1E01;

    pub const VENDOR: u32 = 0x1F00;
    pub const RENDERER: u32 = 0x1F01;
    pub const VERSION: u32 = 0x1F02;
    pub const SHADING_LANGUAGE_VERSION: u32 = 0x8B8C;
    pub const MAJOR_VERSION: u32 = 0x821B;
    pub const MINOR_VERSION: u32 = 0x821C;
    pub const NUM_EXTENSIONS: u32 = 0x821D;

    pub const TEXTURE0: u32 = 0x84C0;
    pub const RED: u32 = 0x1903;
    pub const RGBA: u32 = 0x1908;
    pub const R8: u32 = 0x8229;
    pub const RGBA8: u32 = 0x8058;
    pub const NEAREST: u32 = 0x2600;
    pub const LINEAR: u32 = 0x2601;
    pub const LINEAR_MIPMAP_LINEAR: u32 = 0x2703;
    pub const TEXTURE_MAG_FILTER: u32 = 0x2800;
    pub const TEXTURE_MIN_FILTER: u32 = 0x2801;
    pub const TEXTURE_WRAP_S: u32 = 0x2802;
    pub const TEXTURE_WRAP_T: u32 = 0x2803;
    pub const REPEAT: u32 = 0x2901;
    pub const CLAMP_TO_EDGE: u32 = 0x812F;
    pub const PACK_ALIGNMENT: u32 = 0x0D05;
    pub const UNPACK_ALIGNMENT: u32 = 0x0CF5;

    pub const ARRAY_BUFFER: u32 = 0x8892;
    pub const ELEMENT_ARRAY_BUFFER: u32 = 0x8893;
    pub const PIXEL_UNPACK_BUFFER: u32 = 0x88EC;

    pub const FRAMEBUFFER: u32 = 0x8D40;
    pub const READ_FRAMEBUFFER: u32 = 0x8CA8;
    pub const DRAW_FRAMEBUFFER: u32 = 0x8CA9;
    pub const COLOR_ATTACHMENT0: u32 = 0x8CE0;
    pub const FRAMEBUFFER_COMPLETE: u32 = 0x8CD5;
    pub const DEPTH: u32 = 0x1801;
    pub const STENCIL: u32 = 0x1802;

    pub const VERTEX_SHADER: u32 = 0x8B31;
    pub const FRAGMENT_SHADER: u32 = 0x8B30;
    pub const COMPILE_STATUS: u32 = 0x8B81;
    pub const LINK_STATUS: u32 = 0x8B82;
    pub const INFO_LOG_LENGTH: u32 = 0x8B84;
    pub const ACTIVE_UNIFORMS: u32 = 0x8B86;
    pub const UNSIGNED_BYTE: u32 = 0x1401;
    pub const INT: u32 = 0x1404;
    pub const FLOAT: u32 = 0x1406;
    pub const FLOAT_VEC2: u32 = 0x8B50;
    pub const FLOAT_VEC4: u32 = 0x8B52;
    pub const BOOL: u32 = 0x8B56;
}

/// A rectangle from the bottom left of the window.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Place {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
}

/// The end of a writing in a memory of the driver.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Mapping {
    Written,
    /// The driver lost what was written
    Lost,
    /// The driver does not lend this memory
    Refused,
}

/// What the graphics card has read of a memory.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Transfer {
    Done,
    Running,
    Failed,
}

/// The functions of the driver, for the context of the window. Each one is a call of OpenGL.
pub trait Gl {
    /// A mark in the work of the graphics card
    type Fence;

    fn error(&self) -> u32;
    fn string(&self, name: u32) -> Vec<u8>;
    fn extension(&self, index: u32) -> Vec<u8>;
    fn integer(&self, name: u32) -> i32;

    fn enable(&self, what: u32, is_on: bool);
    /// For the colors. The window keeps what is opaque
    fn blend(&self, source: u32, destination: u32);
    fn scissor(&self, place: Place);
    fn viewport(&self, place: Place);
    fn clear_color(&self, alpha: f32);
    fn clear_stencil(&self);
    fn clear(&self, what: u32);
    fn color_mask(&self, is_on: bool);
    fn stencil_function(&self, function: u32);
    fn stencil_operation(&self, when_drawn: u32);
    fn active_texture(&self, unit: u32);
    fn pixel_store(&self, name: u32, value: i32);

    fn new_buffers(&self, buffers: &mut [u32]);
    fn delete_buffers(&self, buffers: &[u32]);
    fn bind_buffer(&self, target: u32, buffer: u32);
    /// A memory without content, for what changes at each frame
    fn new_storage(&self, target: u32, bytes: usize);
    fn indices(&self, indices: &[u16]);
    /// Lends the place of `count` corners to `write`, which cannot read it
    fn map_corners(
        &self,
        first: usize,
        count: usize,
        write: &mut dyn FnMut(&mut [Corner]),
    ) -> Mapping;
    fn put_corners(&self, first: usize, corners: &[Corner]);
    /// Copies pixels to the start of a memory
    fn map_pixels(&self, pixels: &[u8]) -> Mapping;
    fn new_fence(&self) -> Option<Self::Fence>;
    fn fence_state(&self, fence: &Self::Fence) -> Transfer;
    fn delete_fence(&self, fence: Self::Fence);

    fn new_texture(&self) -> u32;
    fn delete_textures(&self, textures: &[u32]);
    fn bind_texture(&self, texture: u32);
    fn texture_parameter(&self, name: u32, value: u32);
    fn texture_storage(&self, levels: u32, format: u32, size: [u32; 2]);
    /// Pixels from the memory, or from the buffer that is bound
    fn texture_pixels(&self, place: [u32; 4], format: u32, pixels: Option<&[u8]>);
    fn make_mipmaps(&self);

    fn new_framebuffer(&self) -> u32;
    fn delete_framebuffer(&self, framebuffer: u32);
    fn bind_framebuffer(&self, target: u32, framebuffer: u32);
    fn draw_in_texture(&self, texture: u32);
    fn framebuffer_status(&self, target: u32) -> u32;
    fn forget_framebuffer(&self, target: u32, parts: &[u32]);
    /// From the corners of a rectangle to those of another one
    fn copy_framebuffer(&self, from: [i32; 4], to: [i32; 4]);
    fn read_pixels(&self, width: i32, height: i32) -> Vec<u8>;

    fn new_shader(&self, kind: u32) -> u32;
    fn compile(&self, shader: u32, code: &[u8]);
    fn shader_value(&self, shader: u32, name: u32) -> i32;
    fn shader_log(&self, shader: u32, length: i32) -> Vec<u8>;
    fn delete_shader(&self, shader: u32);
    fn new_program(&self) -> u32;
    fn attach(&self, program: u32, shader: u32);
    fn link(&self, program: u32);
    fn program_value(&self, program: u32, name: u32) -> i32;
    fn program_log(&self, program: u32, length: i32) -> Vec<u8>;
    fn delete_program(&self, program: u32);
    fn use_program(&self, program: u32);

    fn attribute(&self, program: u32, name: &str) -> i32;
    fn uniform(&self, program: u32, name: &[u8]) -> i32;
    /// The name and the type of a uniform
    fn active_uniform(&self, program: u32, index: u32) -> (Vec<u8>, u32);
    fn set_integer(&self, uniform: i32, value: i32);
    fn set_float(&self, uniform: i32, value: f32);
    fn set_two(&self, uniform: i32, value: [f32; 2]);
    fn set_four(&self, uniform: i32, value: [f32; 4]);
    fn set_matrix(&self, uniform: i32, matrix: &[f32; 16]);

    fn new_vertex_array(&self) -> u32;
    fn delete_vertex_array(&self, array: u32);
    fn bind_vertex_array(&self, array: u32);
    /// Where a value is in the corners: how many numbers, their type, and the place of the first one in bytes
    fn vertex_values(&self, attribute: u32, count: i32, kind: u32, offset: usize);
    fn draw(&self, mode: u32, first: i32, count: i32);
    /// Triangles, by their indices from a place in bytes
    fn draw_indexed(&self, count: i32, offset: usize);
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Level {
    Error,
    Warning,
    Info,
}

/// What the drawing needs to know of the window and of the screen of ES.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Screen {
    pub window_height: i32,
    pub width: i32,
    pub height: i32,
    /// In quarters of a turn
    pub turns: i32,
    /// The number of the frame
    pub frame: i32,
}

/// The rest of ES.
pub trait Host {
    fn log(&self, level: Level, text: &[u8]);
    fn screen(&self) -> Screen;
    /// The content of a resource of ES or of a theme
    fn resource(&self, path: &[u8]) -> Option<Vec<u8>>;
    /// Where a resource is on the disk
    fn resource_path(&self, path: &[u8]) -> Vec<u8>;
    /// The content of a file, empty if it cannot be read
    fn file(&self, path: &[u8]) -> Vec<u8>;
    /// The path of a file named in another one, that is in `folder`
    fn resolve(&self, path: &[u8], folder: &[u8]) -> Vec<u8>;
}
