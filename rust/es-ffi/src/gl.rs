//! The drawing with OpenGL. Without a context, or for a frame that the screen already shows, nothing is drawn.

use crate::gl_driver::{Driver, Find};
use crate::list::List;
use crate::settings::to_path;
use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::files::read_text;
use es_utils::frame_probe::Vertex;
use es_utils::geometry::Screen as Geometry;
use es_utils::geometry::{Rect, Transform};
use es_utils::gl::api::{Host, Level, Screen};
use es_utils::gl::{Blend, Counters, Frames, Kind, New, Parameters, Renderer, Shader};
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

/// What is drawn, and the context where it is.
pub struct Context(pub(crate) Frames<Driver, Functions>);

type Gl<'a> = &'a mut Context;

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

/// # Safety
/// The texts are valid during `'a`.
pub(crate) unsafe fn read_shader<'a>(shader: &Custom) -> Shader<'a> {
    // SAFETY: guaranteed by the caller
    unsafe {
        Shader {
            path: shader.path.get(),
            parameters: read(&shader.parameters),
        }
    }
}

/// Without a window yet. It is never given back: the last textures are when the program ends.
#[no_mangle]
pub extern "C" fn es_gl_new() -> *mut Context {
    Box::into_raw(Box::new(Context(Frames::default())))
}

/// Starts to draw in a context that was just made. Returns false if the driver is too old.
///
/// # Safety
/// The context is the current one until `es_gl_close`, in this thread, that is the only one to use `gl`.
/// `find` gives the functions of OpenGL. Those of `functions` can be called at any time and do not use the drawing.
#[no_mangle]
pub unsafe extern "C" fn es_gl_open(
    gl: Gl,
    functions: &Functions,
    find: Find,
    is_es: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    match unsafe { Driver::new(find) } {
        Ok(driver) => {
            gl.0.open(Renderer::new(driver, *functions, is_es));
            true
        }
        Err(missing) => {
            for name in missing {
                let text = b"OpenGL: the graphics driver has no ";
                functions.log(Level::Error, &[text, name.to_bytes()].concat());
            }
            false
        }
    }
}

/// Before the context is destroyed.
#[no_mangle]
pub extern "C" fn es_gl_close(gl: Gl) {
    gl.0.close();
}

/// Forgets what the themes brought.
#[no_mangle]
pub extern "C" fn es_gl_reset(gl: Gl) {
    if let Some(gl) = gl.0.gl() {
        gl.reset();
    }
}

/// Starts to go through a frame without drawing it. Returns whether it is useful. `frame`: the number of the last one.
#[no_mangle]
pub extern "C" fn es_gl_probe_begin(gl: Gl, has_changed: bool, frame: i32) -> bool {
    gl.0.begin(has_changed, frame)
}

/// Returns whether the frame has to be drawn.
#[no_mangle]
pub extern "C" fn es_gl_probe_end(gl: Gl, has_changed: bool) -> bool {
    gl.0.end(has_changed)
}

#[no_mangle]
pub extern "C" fn es_gl_is_probing(gl: Gl) -> bool {
    gl.0.is_probing()
}

/// The window shows this frame of the main loop.
#[no_mangle]
pub extern "C" fn es_gl_probe_shown(gl: Gl, frame: i32) {
    gl.0.show(frame);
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
    gl.0.create_texture(new, pixels)
}

#[no_mangle]
pub extern "C" fn es_gl_texture_destroy(gl: Gl, texture: u32) {
    gl.0.destroy_texture(texture);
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
    gl.0.update_texture(texture, kind, *place, pixels);
}

#[no_mangle]
pub extern "C" fn es_gl_texture_bind(gl: Gl, texture: u32) {
    gl.0.bind(texture);
}

/// The screen has another size, or another place in the window.
#[no_mangle]
pub extern "C" fn es_gl_fit(gl: Gl, screen: &Geometry) {
    gl.0.fit(screen);
}

/// Only the margins of the screen changed.
#[no_mangle]
pub extern "C" fn es_gl_fit_margins(gl: Gl, screen: &Geometry) {
    gl.0.fit_margins(screen);
}

#[no_mangle]
pub extern "C" fn es_gl_set_matrix(gl: Gl, matrix: &Transform) {
    gl.0.set_matrix(matrix);
}

/// Only this part of the screen is drawn from now on, in the one that already was.
#[no_mangle]
pub extern "C" fn es_gl_push_clip(gl: Gl, part: Rect, screen: &Geometry) {
    gl.0.push_clip(part, screen);
}

/// Back to the part before. Returns false if there was none.
#[no_mangle]
pub extern "C" fn es_gl_pop_clip(gl: Gl, screen: &Geometry) -> bool {
    gl.0.pop_clip(screen)
}

/// Whether a part of this place can be drawn: x, y, width and height.
#[no_mangle]
pub extern "C" fn es_gl_shows(gl: Gl, place: &[f32; 4], screen: &Geometry) -> bool {
    gl.0.is_visible(*place, screen)
}

/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_gl_draw_lines(gl: Gl, vertices: List<Vertex>, blend: Blend) {
    // SAFETY: guaranteed by the caller
    gl.0.draw_lines(unsafe { vertices.get() }, blend);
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
    // SAFETY: guaranteed by the caller
    let shader = shader.map(|shader| unsafe { read_shader(shader) });
    // SAFETY: guaranteed by the caller
    let vertices = unsafe { vertices.get() };
    gl.0.draw_strip(vertices, blend, has_changed, shader.as_ref());
}

/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_gl_draw_fan(gl: Gl, vertices: List<Vertex>, blend: Blend) {
    // SAFETY: guaranteed by the caller
    gl.0.draw_fan(unsafe { vertices.get() }, blend);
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
    gl.0.draw_rectangle(*place, *colors, border, radius);
}

/// `colors`: the first and the last, from the top or from the left.
#[no_mangle]
pub extern "C" fn es_gl_draw_plain(
    gl: Gl,
    place: &[f32; 4],
    colors: &[u32; 2],
    from_top: bool,
    blend: Blend,
) {
    gl.0.draw_plain(*place, *colors, from_top, blend);
}

/// With round corners.
#[no_mangle]
pub extern "C" fn es_gl_draw_round(
    gl: Gl,
    place: &[f32; 4],
    radius: f32,
    color: u32,
    blend: Blend,
) {
    gl.0.draw_round(*place, radius, color, blend);
}

/// What is drawn next is cut by a rectangle with round corners.
#[no_mangle]
pub extern "C" fn es_gl_cut_round(gl: Gl, place: &[f32; 4], radius: f32) {
    gl.0.cut_round(*place, radius);
}

#[no_mangle]
pub extern "C" fn es_gl_disable_stencil(gl: Gl) {
    gl.0.disable_stencil();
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
    let path = unsafe { path.get() };
    gl.0.gl().is_some_and(|gl| gl.knows_corners(path))
}

/// Before the window shows what was drawn.
#[no_mangle]
pub extern "C" fn es_gl_end_frame(gl: Gl) {
    if let Some(gl) = gl.0.gl() {
        gl.end_frame();
    }
}

#[no_mangle]
pub extern "C" fn es_gl_start_frame(gl: Gl, is_transparent: bool) {
    if let Some(gl) = gl.0.gl() {
        gl.start_frame(is_transparent);
    }
}

#[no_mangle]
pub extern "C" fn es_gl_counters(gl: Gl, counters: &mut Counters) {
    *counters = gl.0.gl().map_or_else(Counters::default, |gl| gl.counters());
}

#[no_mangle]
pub extern "C" fn es_gl_reset_counters(gl: Gl) {
    if let Some(gl) = gl.0.gl() {
        gl.reset_counters();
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
    if let Some(gl) = gl.0.gl() {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(&gl.picture(width, height)) };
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
    for (name, value) in gl.0.gl().map_or_else(Vec::new, |gl| gl.information()) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, name.as_bytes().into(), value.as_slice().into()) };
    }
}
