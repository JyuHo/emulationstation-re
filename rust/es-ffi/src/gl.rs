//! The drawing with OpenGL. Without a context, nothing is done.

use crate::gl_driver::{Driver, Find};
use crate::list::List;
use crate::settings::to_path;
use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::files::read_text;
use es_utils::frame_probe::Vertex;
use es_utils::geometry::Transform;
use es_utils::gl::api::{Host, Level, Place, Screen};
use es_utils::gl::{Blend, Counters, Kind, New, Parameters, Renderer, Shader};
use std::ffi::c_void;

/// What the drawing asks of C++. These functions do not draw.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Functions {
    log: unsafe extern "C" fn(Level, Text),
    screen: unsafe extern "C" fn(&mut Screen),
    /// Returns whether there is such a resource
    resource: unsafe extern "C" fn(path: Text, out: *mut c_void, append: Append) -> bool,
    resource_path: unsafe extern "C" fn(path: Text, out: *mut c_void, append: Append),
    resolve: unsafe extern "C" fn(path: Text, folder: Text, out: *mut c_void, append: Append),
}

impl Host for Functions {
    fn log(&self, level: Level, text: &[u8]) {
        // SAFETY: guaranteed by the caller of `es_gl_open`
        unsafe { (self.log)(level, text.into()) }
    }

    fn screen(&self) -> Screen {
        let mut screen = Screen::default();
        // SAFETY: as above
        unsafe { (self.screen)(&mut screen) };
        screen
    }

    fn resource(&self, path: &[u8]) -> Option<Vec<u8>> {
        let mut content = Vec::new();
        let out = (&raw mut content).cast();
        // SAFETY: as above, and `out` is a `Vec<u8>`
        let is_there = unsafe { (self.resource)(path.into(), out, append_to_vec) };
        is_there.then_some(content)
    }

    fn resource_path(&self, path: &[u8]) -> Vec<u8> {
        let mut full = Vec::new();
        // SAFETY: as above
        unsafe { (self.resource_path)(path.into(), (&raw mut full).cast(), append_to_vec) };
        full
    }

    fn file(&self, path: &[u8]) -> Vec<u8> {
        read_text(to_path(path))
    }

    fn resolve(&self, path: &[u8], folder: &[u8]) -> Vec<u8> {
        let mut full = Vec::new();
        let out = (&raw mut full).cast();
        // SAFETY: as above
        unsafe { (self.resolve)(path.into(), folder.into(), out, append_to_vec) };
        full
    }
}

/// A context, and what is in it.
pub struct Context(Renderer<Driver, Functions>);

type Gl<'a> = Option<&'a mut Context>;

/// A value that a theme gives to a shader.
#[repr(C)]
pub struct Parameter {
    name: Text,
    value: Text,
}

/// # Safety
/// The texts are valid during `'a`.
unsafe fn read<'a>(parameters: &List<Parameter>) -> Parameters<'a> {
    // SAFETY: guaranteed by the caller
    let parameters = unsafe { parameters.get() }.iter();
    parameters
        .map(|parameter| {
            // SAFETY: guaranteed by the caller
            unsafe { (parameter.name.get(), parameter.value.get()) }
        })
        .collect()
}

/// The shader of a theme.
#[repr(C)]
pub struct Custom {
    path: Text,
    parameters: List<Parameter>,
}

/// Starts to draw in a context that was just made. Returns null if the driver is too old.
///
/// # Safety
/// The context is the current one until `es_gl_close`, in this thread, that is the only one to use the result.
/// `find` gives the functions of OpenGL. Those of `functions` can be called at any time and do not use the drawing.
#[no_mangle]
pub unsafe extern "C" fn es_gl_open(
    functions: &Functions,
    find: Find,
    is_es: bool,
) -> *mut Context {
    // SAFETY: guaranteed by the caller
    match unsafe { Driver::new(find) } {
        Ok(driver) => {
            let renderer = Renderer::new(driver, *functions, is_es);
            Box::into_raw(Box::new(Context(renderer)))
        }
        Err(missing) => {
            for name in missing {
                let text = b"OpenGL: the graphics driver has no ";
                functions.log(Level::Error, &[text, name.to_bytes()].concat());
            }
            std::ptr::null_mut()
        }
    }
}

/// # Safety
/// `gl` comes from `es_gl_open`, and it is not used after. Its context still exists.
#[no_mangle]
pub unsafe extern "C" fn es_gl_close(gl: *mut Context) {
    if !gl.is_null() {
        // SAFETY: guaranteed by the caller
        unsafe { Box::from_raw(gl) }.0.close();
    }
}

/// Forgets what the themes brought.
#[no_mangle]
pub extern "C" fn es_gl_reset(gl: Gl) {
    if let Some(gl) = gl {
        gl.0.reset();
    }
}

/// How many bytes `pixels` has for this size, or none if it is null.
///
/// # Safety
/// `pixels` has the pixels of this size, or it is null.
unsafe fn pixels<'a>(pixels: *const u8, kind: Kind, [width, height]: [u32; 2]) -> Option<&'a [u8]> {
    if pixels.is_null() {
        return None;
    }
    let length = (width as usize)
        .checked_mul(height as usize)?
        .checked_mul(kind.bytes())?;
    // SAFETY: guaranteed by the caller
    Some(unsafe { crate::bytes(pixels, length) })
}

/// Returns 0 if the texture cannot be made.
///
/// # Safety
/// `data` has the pixels of the texture, or it is null.
#[no_mangle]
pub unsafe extern "C" fn es_gl_texture_create(gl: Gl, new: New, data: *const u8) -> u32 {
    // SAFETY: guaranteed by the caller
    let pixels = unsafe { pixels(data, new.kind, new.size) };
    gl.map_or(0, |gl| gl.0.create_texture(new, pixels))
}

#[no_mangle]
pub extern "C" fn es_gl_texture_destroy(gl: Gl, texture: u32) {
    if let Some(gl) = gl {
        gl.0.destroy_texture(texture);
    }
}

/// `place`: x, y, width and height.
///
/// # Safety
/// `data` has the pixels of this place, or it is null.
#[no_mangle]
pub unsafe extern "C" fn es_gl_texture_update(
    gl: Gl,
    texture: u32,
    kind: Kind,
    place: &[u32; 4],
    data: *const u8,
) {
    // SAFETY: guaranteed by the caller
    let pixels = unsafe { pixels(data, kind, [place[2], place[3]]) };
    if let Some(gl) = gl {
        gl.0.update_texture(texture, kind, *place, pixels);
    }
}

#[no_mangle]
pub extern "C" fn es_gl_texture_bind(gl: Gl, texture: u32) {
    if let Some(gl) = gl {
        gl.0.bind(texture);
    }
}

/// In bytes, for all the textures.
#[no_mangle]
pub extern "C" fn es_gl_texture_memory(gl: Gl) -> usize {
    gl.map_or(0, |gl| gl.0.memory())
}

#[no_mangle]
pub extern "C" fn es_gl_set_projection(gl: Gl, projection: &Transform) {
    if let Some(gl) = gl {
        gl.0.set_projection(projection);
    }
}

#[no_mangle]
pub extern "C" fn es_gl_set_matrix(gl: Gl, matrix: &Transform) {
    if let Some(gl) = gl {
        gl.0.set_matrix(matrix);
    }
}

/// From the top left of the window.
#[no_mangle]
pub extern "C" fn es_gl_set_viewport(gl: Gl, place: Place) {
    if let Some(gl) = gl {
        gl.0.set_viewport(place);
    }
}

/// An empty place is the whole window.
#[no_mangle]
pub extern "C" fn es_gl_set_scissor(gl: Gl, place: Place) {
    if let Some(gl) = gl {
        gl.0.set_scissor(place);
    }
}

/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_gl_draw_lines(gl: Gl, vertices: List<Vertex>, blend: Blend) {
    if let Some(gl) = gl {
        // SAFETY: guaranteed by the caller
        gl.0.draw_lines(unsafe { vertices.get() }, blend);
    }
}

/// `has_changed`: it is not the strip that was drawn just before. `shader` is null for those of ES.
///
/// # Safety
/// The list and the shader are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gl_draw_strip(
    gl: Gl,
    vertices: List<Vertex>,
    blend: Blend,
    has_changed: bool,
    shader: Option<&Custom>,
) {
    let Some(gl) = gl else {
        return;
    };
    // SAFETY: guaranteed by the caller
    let shader = shader.map(|shader| unsafe {
        Shader {
            path: shader.path.get(),
            parameters: read(&shader.parameters),
        }
    });
    // SAFETY: guaranteed by the caller
    let vertices = unsafe { vertices.get() };
    gl.0.draw_strip(vertices, blend, has_changed, shader.as_ref());
}

/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_gl_draw_fan(gl: Gl, vertices: List<Vertex>, blend: Blend) {
    if let Some(gl) = gl {
        // SAFETY: guaranteed by the caller
        gl.0.draw_fan(unsafe { vertices.get() }, blend);
    }
}

/// `colors`: of the inside, then of the border.
#[no_mangle]
pub extern "C" fn es_gl_draw_rectangle(
    gl: Gl,
    place: &[f32; 4],
    colors: &[u32; 2],
    border: f32,
    radius: f32,
) {
    if let Some(gl) = gl {
        gl.0.draw_rectangle(*place, *colors, border, radius);
    }
}

/// What is drawn next is cut by this shape.
///
/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_gl_set_stencil(gl: Gl, vertices: List<Vertex>) {
    if let Some(gl) = gl {
        // SAFETY: guaranteed by the caller
        gl.0.set_stencil(unsafe { vertices.get() });
    }
}

#[no_mangle]
pub extern "C" fn es_gl_disable_stencil(gl: Gl) {
    if let Some(gl) = gl {
        gl.0.disable_stencil();
    }
}

/// Changes a part of the screen. With `is_kept`, returns a new texture with the result instead, or 0.
///
/// # Safety
/// The path and the parameters are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gl_apply_effect(
    gl: Gl,
    path: Text,
    place: &[f32; 4],
    parameters: List<Parameter>,
    is_kept: bool,
) -> u32 {
    let Some(gl) = gl else {
        return 0;
    };
    // SAFETY: guaranteed by the caller
    let (path, parameters) = unsafe { (path.get(), read(&parameters)) };
    gl.0.apply_effect(path, *place, &parameters, is_kept)
}

/// Whether the shader makes the round corners by itself.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_gl_shader_knows_corners(gl: Gl, path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    gl.is_some_and(|gl| gl.0.knows_corners(unsafe { path.get() }))
}

/// Before the window shows what was drawn.
#[no_mangle]
pub extern "C" fn es_gl_end_frame(gl: Gl) {
    if let Some(gl) = gl {
        gl.0.end_frame();
    }
}

#[no_mangle]
pub extern "C" fn es_gl_start_frame(gl: Gl, is_transparent: bool) {
    if let Some(gl) = gl {
        gl.0.start_frame(is_transparent);
    }
}

#[no_mangle]
pub extern "C" fn es_gl_counters(gl: Gl, counters: &mut Counters) {
    *counters = gl.map_or_else(Counters::default, |gl| gl.0.counters());
}

#[no_mangle]
pub extern "C" fn es_gl_reset_counters(gl: Gl) {
    if let Some(gl) = gl {
        gl.0.reset_counters();
    }
}

/// Gives what was drawn, from the top: four bytes for each pixel.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_gl_picture(
    gl: Gl,
    width: i32,
    height: i32,
    out: *mut c_void,
    append: Append,
) {
    if let Some(gl) = gl {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(&gl.0.picture(width, height)) };
    }
}

/// Gives the names and the values of what the driver is.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_gl_information(
    gl: Gl,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, name: Text, value: Text),
) {
    for (name, value) in gl.map_or_else(Vec::new, |gl| gl.0.information()) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, name.as_bytes().into(), value.as_slice().into()) };
    }
}
