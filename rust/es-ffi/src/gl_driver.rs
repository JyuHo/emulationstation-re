//! The functions of OpenGL, that the driver gives once there is a context.

use es_utils::gl::api::{name, Gl, Mapping, Place, Transfer};
use es_utils::quads::Corner;
use std::ffi::{c_char, c_void, CStr, CString};
use std::ptr::{null, null_mut};

/// Finds a function of the driver by its name.
pub type Find = unsafe extern "C" fn(name: *const c_char) -> *const c_void;

/// A `GLsync`
type Sync = *mut c_void;

const FALSE: u8 = 0;
const MAP_WRITE: u32 = 0x0002;
const MAP_INVALIDATE_RANGE: u32 = 0x0004;
const MAP_INVALIDATE_BUFFER: u32 = 0x0008;
const MAP_UNSYNCHRONIZED: u32 = 0x0020;
const TEXTURE_2D: u32 = 0x0DE1;
const TEXTURE_MAX_LEVEL: u32 = 0x813D;
const UNSIGNED_SHORT: u32 = 0x1403;
const STREAM_DRAW: u32 = 0x88E0;
const STATIC_DRAW: u32 = 0x88E4;
const SYNC_GPU_COMMANDS_COMPLETE: u32 = 0x9117;
const ALREADY_SIGNALED: u32 = 0x911A;
const TIMEOUT_EXPIRED: u32 = 0x911B;
const CONDITION_SATISFIED: u32 = 0x911C;

/// The driver, with the types of its functions. The names are those of OpenGL.
macro_rules! driver {
    ($($field:ident $name:literal ($($argument:ty),*) $(-> $result:ty)?;)*) => {
        pub struct Driver {
            $($field: unsafe extern "system" fn($($argument),*) $(-> $result)?,)*
            invalidate_framebuffer: Option<unsafe extern "system" fn(u32, i32, *const u32)>,
            tex_storage: Option<unsafe extern "system" fn(u32, i32, u32, i32, i32)>,
        }

        impl Driver {
            /// Gives the names of the functions that are missing.
            ///
            /// # Safety
            /// `find` gives the functions of OpenGL. The driver is only used while its context is the current one.
            pub unsafe fn new(find: Find) -> Result<Self, Vec<&'static CStr>> {
                let mut missing = Vec::new();
                $(
                    // SAFETY: guaranteed by the caller
                    let $field = unsafe { find($name.as_ptr()) };
                    if $field.is_null() {
                        missing.push($name);
                    }
                )*
                if !missing.is_empty() {
                    return Err(missing);
                }
                // SAFETY: guaranteed by the caller. The functions have these types in every OpenGL, and they are not null;
                // for the last two, null is `None`
                unsafe {
                    Ok(Self {
                        $($field: std::mem::transmute::<
                            *const c_void,
                            unsafe extern "system" fn($($argument),*) $(-> $result)?,
                        >($field),)*
                        invalidate_framebuffer: std::mem::transmute::<
                            *const c_void,
                            Option<unsafe extern "system" fn(u32, i32, *const u32)>,
                        >(find(c"glInvalidateFramebuffer".as_ptr())),
                        tex_storage: std::mem::transmute::<
                            *const c_void,
                            Option<unsafe extern "system" fn(u32, i32, u32, i32, i32)>,
                        >(find(c"glTexStorage2D".as_ptr())),
                    })
                }
            }
        }
    };
}

driver! {
    get_error c"glGetError" () -> u32;
    get_string c"glGetString" (u32) -> *const u8;
    get_string_at c"glGetStringi" (u32, u32) -> *const u8;
    get_integer c"glGetIntegerv" (u32, *mut i32);
    enable c"glEnable" (u32);
    disable c"glDisable" (u32);
    blend_func c"glBlendFuncSeparate" (u32, u32, u32, u32);
    scissor c"glScissor" (i32, i32, i32, i32);
    viewport c"glViewport" (i32, i32, i32, i32);
    clear_color c"glClearColor" (f32, f32, f32, f32);
    clear_stencil c"glClearStencil" (i32);
    clear c"glClear" (u32);
    color_mask c"glColorMask" (u8, u8, u8, u8);
    stencil_func c"glStencilFunc" (u32, i32, u32);
    stencil_op c"glStencilOp" (u32, u32, u32);
    active_texture c"glActiveTexture" (u32);
    pixel_store c"glPixelStorei" (u32, i32);

    gen_buffers c"glGenBuffers" (i32, *mut u32);
    delete_buffers c"glDeleteBuffers" (i32, *const u32);
    bind_buffer c"glBindBuffer" (u32, u32);
    buffer_data c"glBufferData" (u32, isize, *const c_void, u32);
    buffer_part c"glBufferSubData" (u32, isize, isize, *const c_void);
    map_buffer c"glMapBufferRange" (u32, isize, isize, u32) -> *mut c_void;
    unmap_buffer c"glUnmapBuffer" (u32) -> u8;
    fence_sync c"glFenceSync" (u32, u32) -> Sync;
    client_wait c"glClientWaitSync" (Sync, u32, u64) -> u32;
    delete_sync c"glDeleteSync" (Sync);

    gen_textures c"glGenTextures" (i32, *mut u32);
    delete_textures c"glDeleteTextures" (i32, *const u32);
    bind_texture c"glBindTexture" (u32, u32);
    tex_parameter c"glTexParameteri" (u32, u32, i32);
    tex_image c"glTexImage2D" (u32, i32, i32, i32, i32, i32, u32, u32, *const c_void);
    tex_part c"glTexSubImage2D" (u32, i32, i32, i32, i32, i32, u32, u32, *const c_void);
    generate_mipmap c"glGenerateMipmap" (u32);

    gen_framebuffers c"glGenFramebuffers" (i32, *mut u32);
    delete_framebuffers c"glDeleteFramebuffers" (i32, *const u32);
    bind_framebuffer c"glBindFramebuffer" (u32, u32);
    framebuffer_texture c"glFramebufferTexture2D" (u32, u32, u32, u32, i32);
    check_framebuffer c"glCheckFramebufferStatus" (u32) -> u32;
    blit_framebuffer c"glBlitFramebuffer" (i32, i32, i32, i32, i32, i32, i32, i32, u32, u32);
    read_pixels c"glReadPixels" (i32, i32, i32, i32, u32, u32, *mut c_void);

    create_shader c"glCreateShader" (u32) -> u32;
    shader_source c"glShaderSource" (u32, i32, *const *const u8, *const i32);
    compile_shader c"glCompileShader" (u32);
    get_shader c"glGetShaderiv" (u32, u32, *mut i32);
    get_shader_log c"glGetShaderInfoLog" (u32, i32, *mut i32, *mut u8);
    delete_shader c"glDeleteShader" (u32);
    create_program c"glCreateProgram" () -> u32;
    attach_shader c"glAttachShader" (u32, u32);
    link_program c"glLinkProgram" (u32);
    get_program c"glGetProgramiv" (u32, u32, *mut i32);
    get_program_log c"glGetProgramInfoLog" (u32, i32, *mut i32, *mut u8);
    delete_program c"glDeleteProgram" (u32);
    use_program c"glUseProgram" (u32);

    get_attribute c"glGetAttribLocation" (u32, *const c_char) -> i32;
    get_uniform c"glGetUniformLocation" (u32, *const c_char) -> i32;
    get_active_uniform c"glGetActiveUniform" (u32, u32, i32, *mut i32, *mut i32, *mut u32, *mut u8);
    uniform_integer c"glUniform1i" (i32, i32);
    uniform_float c"glUniform1f" (i32, f32);
    uniform_two c"glUniform2f" (i32, f32, f32);
    uniform_four c"glUniform4f" (i32, f32, f32, f32, f32);
    uniform_matrix c"glUniformMatrix4fv" (i32, i32, u8, *const f32);

    gen_vertex_arrays c"glGenVertexArrays" (i32, *mut u32);
    delete_vertex_arrays c"glDeleteVertexArrays" (i32, *const u32);
    bind_vertex_array c"glBindVertexArray" (u32);
    vertex_pointer c"glVertexAttribPointer" (u32, i32, u32, u8, i32, *const c_void);
    enable_vertex_array c"glEnableVertexAttribArray" (u32);
    draw_arrays c"glDrawArrays" (u32, i32, i32);
    draw_elements c"glDrawElements" (u32, i32, u32, *const c_void);
}

/// A call of the driver.
macro_rules! gl {
    ($self:ident.$function:ident($($argument:expr),* $(,)?)) => {
        // SAFETY: the context is the current one, as `Driver::new` asks, and the pointers that are given are valid for the
        // time of the call
        unsafe { ($self.$function)($($argument),*) }
    };
}

/// # Safety
/// The text ends with a zero, or it is null.
unsafe fn text(text: *const u8) -> Vec<u8> {
    if text.is_null() {
        return Vec::new();
    }
    // SAFETY: guaranteed by the caller
    unsafe { CStr::from_ptr(text.cast()) }.to_bytes().to_vec()
}

/// Reads a text of at most `length` bytes, that `read` writes with a zero at its end.
fn written(length: i32, read: impl FnOnce(i32, *mut i32, *mut u8)) -> Vec<u8> {
    let length = length.max(0);
    let mut text = vec![0; length as usize + 1];
    let mut count = 0;
    read(length, &mut count, text.as_mut_ptr());
    text.truncate(count.clamp(0, length) as usize);
    text
}

/// One name of the driver.
fn one(make: impl FnOnce(*mut u32)) -> u32 {
    let mut name = 0;
    make(&mut name);
    name
}

fn value(read: impl FnOnce(*mut i32)) -> i32 {
    let mut value = 0;
    read(&mut value);
    value
}

fn pointer(pixels: Option<&[u8]>) -> *const c_void {
    pixels.map_or(null(), |pixels| pixels.as_ptr().cast())
}

impl Driver {
    /// Lends `size` bytes of the buffer that is bound. `write` gets a place that is not null.
    fn map(
        &self,
        target: u32,
        place: [usize; 2],
        access: u32,
        write: impl FnOnce(*mut c_void),
    ) -> Mapping {
        let [start, size] = place.map(|bytes| bytes as isize);
        let mapped = gl!(self.map_buffer(target, start, size, MAP_WRITE | access));
        if mapped.is_null() {
            return Mapping::Refused;
        }
        write(mapped);
        if gl!(self.unmap_buffer(target)) == FALSE {
            Mapping::Lost
        } else {
            Mapping::Written
        }
    }
}

impl Gl for Driver {
    type Fence = Sync;

    fn error(&self) -> u32 {
        gl!(self.get_error())
    }

    fn string(&self, name: u32) -> Vec<u8> {
        let name = gl!(self.get_string(name));
        // SAFETY: the driver gives a text that ends with a zero, or null
        unsafe { text(name) }
    }

    fn extension(&self, index: u32) -> Vec<u8> {
        const EXTENSIONS: u32 = 0x1F03;
        let name = gl!(self.get_string_at(EXTENSIONS, index));
        // SAFETY: as above
        unsafe { text(name) }
    }

    fn integer(&self, name: u32) -> i32 {
        value(|value| gl!(self.get_integer(name, value)))
    }

    fn enable(&self, what: u32, is_on: bool) {
        if is_on {
            gl!(self.enable(what));
        } else {
            gl!(self.disable(what));
        }
    }

    fn blend(&self, source: u32, destination: u32) {
        gl!(self.blend_func(source, destination, name::ONE, name::ONE_MINUS_SRC_ALPHA));
    }

    fn scissor(&self, place: Place) {
        gl!(self.scissor(place.x, place.y, place.width, place.height));
    }

    fn viewport(&self, place: Place) {
        gl!(self.viewport(place.x, place.y, place.width, place.height));
    }

    fn clear_color(&self, alpha: f32) {
        gl!(self.clear_color(0.0, 0.0, 0.0, alpha));
    }

    fn clear_stencil(&self) {
        gl!(self.clear_stencil(0));
    }

    fn clear(&self, what: u32) {
        gl!(self.clear(what));
    }

    fn color_mask(&self, is_on: bool) {
        let is_on = u8::from(is_on);
        gl!(self.color_mask(is_on, is_on, is_on, is_on));
    }

    fn stencil_function(&self, function: u32) {
        gl!(self.stencil_func(function, 1, u32::MAX));
    }

    fn stencil_operation(&self, when_drawn: u32) {
        gl!(self.stencil_op(name::KEEP, name::KEEP, when_drawn));
    }

    fn active_texture(&self, unit: u32) {
        gl!(self.active_texture(unit));
    }

    fn pixel_store(&self, name: u32, value: i32) {
        gl!(self.pixel_store(name, value));
    }

    fn new_buffers(&self, buffers: &mut [u32]) {
        gl!(self.gen_buffers(buffers.len() as i32, buffers.as_mut_ptr()));
    }

    fn delete_buffers(&self, buffers: &[u32]) {
        gl!(self.delete_buffers(buffers.len() as i32, buffers.as_ptr()));
    }

    fn bind_buffer(&self, target: u32, buffer: u32) {
        gl!(self.bind_buffer(target, buffer));
    }

    fn new_storage(&self, target: u32, bytes: usize) {
        gl!(self.buffer_data(target, bytes as isize, null(), STREAM_DRAW));
    }

    fn indices(&self, indices: &[u16]) {
        let (bytes, data) = (size_of_val(indices) as isize, indices.as_ptr().cast());
        gl!(self.buffer_data(name::ELEMENT_ARRAY_BUFFER, bytes, data, STATIC_DRAW));
    }

    fn map_corners(
        &self,
        first: usize,
        count: usize,
        write: &mut dyn FnMut(&mut [Corner]),
    ) -> Mapping {
        // The card can still read the other corners, but not these ones: they were never given
        let access = MAP_INVALIDATE_RANGE | MAP_UNSYNCHRONIZED;
        let place = [first, count].map(|count| count * size_of::<Corner>());
        self.map(name::ARRAY_BUFFER, place, access, |mapped| {
            // SAFETY: the driver lends this place until it is given back. Any bytes make a corner
            write(unsafe { std::slice::from_raw_parts_mut(mapped.cast(), count) });
        })
    }

    fn put_corners(&self, first: usize, corners: &[Corner]) {
        let start = (first * size_of::<Corner>()) as isize;
        let (bytes, data) = (size_of_val(corners) as isize, corners.as_ptr().cast());
        gl!(self.buffer_part(name::ARRAY_BUFFER, start, bytes, data));
    }

    fn map_pixels(&self, pixels: &[u8]) -> Mapping {
        let place = [0, pixels.len()];
        self.map(
            name::PIXEL_UNPACK_BUFFER,
            place,
            MAP_INVALIDATE_BUFFER,
            |mapped| {
                // SAFETY: the driver lends as many bytes, and they are not those of the pixels
                unsafe {
                    mapped
                        .cast::<u8>()
                        .copy_from_nonoverlapping(pixels.as_ptr(), pixels.len())
                };
            },
        )
    }

    fn new_fence(&self) -> Option<Sync> {
        let fence = gl!(self.fence_sync(SYNC_GPU_COMMANDS_COMPLETE, 0));
        (!fence.is_null()).then_some(fence)
    }

    fn fence_state(&self, fence: &Sync) -> Transfer {
        match gl!(self.client_wait(*fence, 0, 0)) {
            ALREADY_SIGNALED | CONDITION_SATISFIED => Transfer::Done,
            TIMEOUT_EXPIRED => Transfer::Running,
            _ => Transfer::Failed,
        }
    }

    fn delete_fence(&self, fence: Sync) {
        gl!(self.delete_sync(fence));
    }

    fn new_texture(&self) -> u32 {
        one(|name| gl!(self.gen_textures(1, name)))
    }

    fn delete_textures(&self, textures: &[u32]) {
        gl!(self.delete_textures(textures.len() as i32, textures.as_ptr()));
    }

    fn bind_texture(&self, texture: u32) {
        gl!(self.bind_texture(TEXTURE_2D, texture));
    }

    fn texture_parameter(&self, name: u32, value: u32) {
        gl!(self.tex_parameter(TEXTURE_2D, name, value as i32));
    }

    fn texture_storage(&self, levels: u32, format: u32, size: [u32; 2]) {
        let [mut width, mut height] = size.map(|size| size as i32);
        if let Some(storage) = self.tex_storage {
            // SAFETY: as for the other functions
            unsafe { storage(TEXTURE_2D, levels as i32, format, width, height) };
            return;
        }
        // It is newer than OpenGL 3.3: the same levels, made one by one
        let pixels = if format == name::R8 {
            name::RED
        } else {
            name::RGBA
        };
        for level in 0..levels as i32 {
            let format = format as i32;
            gl!(self.tex_image(
                TEXTURE_2D,
                level,
                format,
                width,
                height,
                0,
                pixels,
                name::UNSIGNED_BYTE,
                null()
            ));
            (width, height) = ((width / 2).max(1), (height / 2).max(1));
        }
        gl!(self.tex_parameter(TEXTURE_2D, TEXTURE_MAX_LEVEL, levels as i32 - 1));
    }

    fn texture_pixels(&self, place: [u32; 4], format: u32, pixels: Option<&[u8]>) {
        let [x, y, width, height] = place.map(|value| value as i32);
        let pixels = pointer(pixels);
        gl!(self.tex_part(
            TEXTURE_2D,
            0,
            x,
            y,
            width,
            height,
            format,
            name::UNSIGNED_BYTE,
            pixels
        ));
    }

    fn make_mipmaps(&self) {
        gl!(self.generate_mipmap(TEXTURE_2D));
    }

    fn new_framebuffer(&self) -> u32 {
        one(|name| gl!(self.gen_framebuffers(1, name)))
    }

    fn delete_framebuffer(&self, framebuffer: u32) {
        gl!(self.delete_framebuffers(1, &framebuffer));
    }

    fn bind_framebuffer(&self, target: u32, framebuffer: u32) {
        gl!(self.bind_framebuffer(target, framebuffer));
    }

    fn draw_in_texture(&self, texture: u32) {
        let place = name::COLOR_ATTACHMENT0;
        gl!(self.framebuffer_texture(name::DRAW_FRAMEBUFFER, place, TEXTURE_2D, texture, 0));
    }

    fn framebuffer_status(&self, target: u32) -> u32 {
        gl!(self.check_framebuffer(target))
    }

    fn forget_framebuffer(&self, target: u32, parts: &[u32]) {
        // Only a hint for the driver
        if let Some(invalidate) = self.invalidate_framebuffer {
            // SAFETY: as for the other functions
            unsafe { invalidate(target, parts.len() as i32, parts.as_ptr()) };
        }
    }

    fn copy_framebuffer(&self, from: [i32; 4], to: [i32; 4]) {
        let ([a, b, c, d], [e, f, g, h]) = (from, to);
        gl!(self.blit_framebuffer(
            a,
            b,
            c,
            d,
            e,
            f,
            g,
            h,
            name::COLOR_BUFFER_BIT,
            name::NEAREST
        ));
    }

    fn read_pixels(&self, width: i32, height: i32) -> Vec<u8> {
        let mut pixels = vec![0; width.max(0) as usize * height.max(0) as usize * 4];
        let out = pixels.as_mut_ptr().cast();
        gl!(self.read_pixels(0, 0, width, height, name::RGBA, name::UNSIGNED_BYTE, out));
        pixels
    }

    fn new_shader(&self, kind: u32) -> u32 {
        gl!(self.create_shader(kind))
    }

    fn compile(&self, shader: u32, code: &[u8]) {
        let (text, length) = (code.as_ptr(), code.len() as i32);
        gl!(self.shader_source(shader, 1, &text, &length));
        gl!(self.compile_shader(shader));
    }

    fn shader_value(&self, shader: u32, name: u32) -> i32 {
        value(|value| gl!(self.get_shader(shader, name, value)))
    }

    fn shader_log(&self, shader: u32, length: i32) -> Vec<u8> {
        written(length, |length, count, text| {
            gl!(self.get_shader_log(shader, length, count, text));
        })
    }

    fn delete_shader(&self, shader: u32) {
        gl!(self.delete_shader(shader));
    }

    fn new_program(&self) -> u32 {
        gl!(self.create_program())
    }

    fn attach(&self, program: u32, shader: u32) {
        gl!(self.attach_shader(program, shader));
    }

    fn link(&self, program: u32) {
        gl!(self.link_program(program));
    }

    fn program_value(&self, program: u32, name: u32) -> i32 {
        value(|value| gl!(self.get_program(program, name, value)))
    }

    fn program_log(&self, program: u32, length: i32) -> Vec<u8> {
        written(length, |length, count, text| {
            gl!(self.get_program_log(program, length, count, text));
        })
    }

    fn delete_program(&self, program: u32) {
        gl!(self.delete_program(program));
    }

    fn use_program(&self, program: u32) {
        gl!(self.use_program(program));
    }

    fn attribute(&self, program: u32, name: &str) -> i32 {
        CString::new(name).map_or(-1, |name| gl!(self.get_attribute(program, name.as_ptr())))
    }

    fn uniform(&self, program: u32, name: &[u8]) -> i32 {
        CString::new(name).map_or(-1, |name| gl!(self.get_uniform(program, name.as_ptr())))
    }

    fn active_uniform(&self, program: u32, index: u32) -> (Vec<u8>, u32) {
        let (mut size, mut kind) = (0, 0);
        let name = written(256, |length, count, text| {
            gl!(self.get_active_uniform(program, index, length, count, &mut size, &mut kind, text));
        });
        (name, kind)
    }

    fn set_integer(&self, uniform: i32, value: i32) {
        gl!(self.uniform_integer(uniform, value));
    }

    fn set_float(&self, uniform: i32, value: f32) {
        gl!(self.uniform_float(uniform, value));
    }

    fn set_two(&self, uniform: i32, value: [f32; 2]) {
        gl!(self.uniform_two(uniform, value[0], value[1]));
    }

    fn set_four(&self, uniform: i32, value: [f32; 4]) {
        gl!(self.uniform_four(uniform, value[0], value[1], value[2], value[3]));
    }

    fn set_matrix(&self, uniform: i32, matrix: &[f32; 16]) {
        gl!(self.uniform_matrix(uniform, 1, FALSE, matrix.as_ptr()));
    }

    fn new_vertex_array(&self) -> u32 {
        one(|name| gl!(self.gen_vertex_arrays(1, name)))
    }

    fn delete_vertex_array(&self, array: u32) {
        gl!(self.delete_vertex_arrays(1, &array));
    }

    fn bind_vertex_array(&self, array: u32) {
        gl!(self.bind_vertex_array(array));
    }

    fn vertex_values(&self, attribute: u32, count: i32, kind: u32, offset: usize) {
        // The bytes of a color go from 0 to 1
        let is_part = u8::from(kind == name::UNSIGNED_BYTE);
        let (step, start) = (
            size_of::<Corner>() as i32,
            null_mut::<c_void>().wrapping_byte_add(offset),
        );
        gl!(self.vertex_pointer(attribute, count, kind, is_part, step, start));
        gl!(self.enable_vertex_array(attribute));
    }

    fn draw(&self, mode: u32, first: i32, count: i32) {
        gl!(self.draw_arrays(mode, first, count));
    }

    fn draw_indexed(&self, count: i32, offset: usize) {
        let start = null::<c_void>().wrapping_byte_add(offset);
        gl!(self.draw_elements(name::TRIANGLES, count, UNSIGNED_SHORT, start));
    }
}
