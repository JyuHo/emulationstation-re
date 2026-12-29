//! The drawing, with OpenGL 3.3 or OpenGL ES 3. The driver and the rest of ES are behind two traits: `es-ffi` calls the
//! real ones.

pub mod api;
mod default_shaders;
mod draw;
mod effects;
mod files;
mod frames;
mod pixels;
mod program;
mod state;
mod stream;
mod textures;

pub use draw::Shader;
pub use frames::Frames;
pub use program::Parameters;
pub use state::Blend;
pub use textures::{Kind, New};

use crate::geometry::Transform;
use api::{name, Gl, Host, Level, Place, Screen};
use effects::Targets;
use files::Files;
use pixels::Pixels;
use program::Program;
use state::State;
use std::collections::BTreeMap;
use stream::{Batch, Corners};
use textures::Info;

/// What was drawn since the last time that it was asked.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Counters {
    pub quads: u64,
    pub draws: u64,
    pub single_quads: u64,
    pub indexed_batches: u64,
    pub pixel_buffers: u64,
    pub batches: u64,
    pub new_memories: u64,
    /// Large pictures that did not go through a buffer
    pub direct_pixels: u64,
}

/// A context of the driver, and all that ES has in it.
pub struct Renderer<G: Gl, H: Host> {
    gl: G,
    host: H,
    is_es: bool,
    version: (i32, i32),

    projection: Transform,
    world: Transform,
    /// Both, when a program needed them
    both: Option<Transform>,

    state: State,
    /// Those of ES, then those of the themes
    programs: Vec<Program>,
    files: Files,
    current: Option<usize>,

    corners: Corners,
    batch: Batch,
    counters: Counters,

    textures: BTreeMap<u32, Info>,
    bound: u32,
    bound_info: Option<Info>,
    pixels: Pixels<G::Fence>,
    targets: Targets,
}

fn forget_errors(gl: &impl Gl) {
    while gl.error() != name::NO_ERROR {}
}

/// Whether the colors only need the place of the corners: the rectangles can then be put at their place before they are
/// given to the card.
fn is_flat(matrix: &Transform) -> bool {
    let m = &matrix.0;
    [m[2], m[3], m[6], m[7], m[14]] == [0.0; 5] && m[15] == 1.0
}

impl<G: Gl, H: Host> Renderer<G, H> {
    /// For a context that was just made, and that is the current one.
    pub fn new(gl: G, host: H, is_es: bool) -> Self {
        let version = describe(&gl, &host, is_es);
        let shaders = Self::shaders_version(is_es);
        host.log(
            Level::Info,
            format!("GLSL version preprocessor :     {shaders}").as_bytes(),
        );
        let programs = default_shaders::load(&gl, &host, shaders);
        Program::unselect(&gl);
        let corners = Corners::new(&gl, &host);
        let pixels = Pixels::new(&gl);
        let state = State::new(&gl);

        gl.clear_color(1.0);
        gl.clear_stencil();
        gl.active_texture(name::TEXTURE0);
        gl.pixel_store(name::PACK_ALIGNMENT, 1);
        gl.pixel_store(name::UNPACK_ALIGNMENT, 1);
        Self {
            gl,
            host,
            is_es,
            version,
            projection: Transform::IDENTITY,
            world: Transform::IDENTITY,
            both: None,
            state,
            programs,
            files: Files::default(),
            current: None,
            corners,
            batch: Batch::new(),
            counters: Counters::default(),
            textures: BTreeMap::new(),
            bound: 0,
            bound_info: None,
            pixels,
            targets: Targets::default(),
        }
    }

    fn shaders_version(is_es: bool) -> &'static str {
        if is_es {
            program::VERSION_ES
        } else {
            program::VERSION
        }
    }

    /// Forgets what the themes brought.
    pub fn reset(&mut self) {
        self.flush();
        self.use_program(None);
        self.bind(0);
        self.state = State::new(&self.gl);
        for program in &mut self.programs[default_shaders::COUNT..] {
            program.delete(&self.gl);
        }
        self.programs.truncate(default_shaders::COUNT);
        self.files = Files::default();
        self.delete_targets();
    }

    /// Gives everything back, before the context is destroyed.
    pub fn close(mut self) {
        self.flush();
        let counters = &self.counters;
        let quads_per_draw = if counters.batches > 0 {
            counters.quads as f64 / counters.batches as f64
        } else {
            0.0
        };
        let text = format!(
            "GLES3 performance counters: queued quads={}, batch draws={} (single-quad={}, indexed={}), \
             stream orphans={}, quads per draw={quads_per_draw:.2}, PBO uploads={}, \
             direct large-upload fallbacks={}",
            counters.quads,
            counters.batches,
            counters.single_quads,
            counters.indexed_batches,
            counters.new_memories,
            counters.pixel_buffers,
            counters.direct_pixels,
        );
        self.host.log(Level::Info, text.as_bytes());
        self.reset();
        for program in &mut self.programs {
            program.delete(&self.gl);
        }
        self.pixels.delete(&self.gl);
        self.corners.delete(&self.gl);
        let textures: Vec<_> = self.textures.keys().copied().collect();
        if !textures.is_empty() {
            self.gl.delete_textures(&textures);
        }
    }

    /// The next corners are given with this matrix. It has none for those that wait: they are already at their place.
    pub fn set_matrix(&mut self, matrix: &Transform) {
        self.world = *matrix;
        self.both = None;
    }

    pub fn set_projection(&mut self, projection: &Transform) {
        self.flush();
        self.projection = *projection;
        self.both = None;
    }

    /// From the top of the window, but OpenGL starts from its bottom.
    fn above_bottom(&self, place: Place) -> Place {
        let y = self.host.screen().window_height - place.y - place.height;
        Place { y, ..place }
    }

    pub fn set_viewport(&mut self, place: Place) {
        self.flush();
        let place = self.above_bottom(place);
        self.state.set_viewport(&self.gl, place);
    }

    /// The part of the window that can change. An empty one is the whole window.
    pub fn set_scissor(&mut self, place: Place) {
        self.flush();
        let place = (place != Place::default()).then(|| self.above_bottom(place));
        self.state.set_scissor(&self.gl, place);
    }

    fn use_program(&mut self, program: Option<usize>) {
        match program {
            Some(program) => {
                let both = self
                    .both
                    .unwrap_or_else(|| self.projection.after(&self.world));
                self.both = Some(both);
                self.use_program_at(program, &both);
            }
            None => {
                if self.current.take().is_some() {
                    Program::unselect(&self.gl);
                }
            }
        }
    }

    fn use_program_at(&mut self, index: usize, matrix: &Transform) {
        let program = &mut self.programs[index];
        if self.current != Some(index) {
            self.current = Some(index);
            program.select(&self.gl, [self.corners.buffer, self.corners.indices]);
        }
        program.set_matrix(&self.gl, &matrix.0);
    }

    /// Before the window shows what was drawn.
    pub fn end_frame(&mut self) {
        self.flush();
        self.use_program(None);
        self.gl.bind_framebuffer(name::FRAMEBUFFER, 0);
        let useless = [name::DEPTH, name::STENCIL];
        self.gl.forget_framebuffer(name::FRAMEBUFFER, &useless);
    }

    /// The colors and the stencil together: some cards then do not have to read them again.
    pub fn start_frame(&mut self, is_transparent: bool) {
        self.gl.clear_color(if is_transparent { 0.0 } else { 1.0 });
        self.gl
            .clear(name::COLOR_BUFFER_BIT | name::STENCIL_BUFFER_BIT);
    }

    pub fn counters(&self) -> Counters {
        self.counters
    }

    pub fn reset_counters(&mut self) {
        self.counters = Counters::default();
    }

    /// What was drawn, from the top: four bytes for each pixel.
    pub fn picture(&mut self, width: i32, height: i32) -> Vec<u8> {
        self.flush();
        if width <= 0 || height <= 0 {
            return Vec::new();
        }
        self.gl.pixel_store(name::PACK_ALIGNMENT, 1);
        let mut pixels = self.gl.read_pixels(width, height);
        let line = width as usize * 4;
        let lines = pixels.len() / line;
        let (top, bottom) = pixels.split_at_mut(lines / 2 * line);
        let bottom = bottom.chunks_exact_mut(line).rev();
        for (top, bottom) in top.chunks_exact_mut(line).zip(bottom) {
            top.swap_with_slice(bottom);
        }
        pixels
    }

    /// For the page of the system: names and values.
    pub fn information(&self) -> Vec<(&'static str, Vec<u8>)> {
        let api = api_name(self.is_es, self.version).into_bytes();
        let mut information = vec![("GRAPHICS API", api)];
        let texts = [
            ("VENDOR", name::VENDOR),
            ("RENDERER", name::RENDERER),
            ("VERSION", name::VERSION),
            ("GLSL", name::SHADING_LANGUAGE_VERSION),
        ];
        information.extend(texts.map(|(title, name)| (title, self.gl.string(name))));
        information.retain(|(_, value)| !value.is_empty());
        information
    }
}

fn api_name(is_es: bool, (major, minor): (i32, i32)) -> String {
    let es = if is_es { "ES " } else { "" };
    format!("OPENGL {es}{major}.{minor}")
}

/// Writes in the log what the driver is. Returns its version, that can be newer than the one that was asked.
fn describe(gl: &impl Gl, host: &impl Host, is_es: bool) -> (i32, i32) {
    let log = |title: &str, value: &[u8]| {
        host.log(Level::Info, &[title.as_bytes(), value].concat());
    };
    forget_errors(gl);
    let found = [name::MAJOR_VERSION, name::MINOR_VERSION].map(|name| gl.integer(name));
    let is_known = gl.error() == name::NO_ERROR && found[0] >= 3;
    let version = if is_known { found.into() } else { (3, 0) };

    let count = u32::try_from(gl.integer(name::NUM_EXTENSIONS)).unwrap_or(0);
    let extensions: Vec<_> = (0..count)
        .map(|index| gl.extension(index))
        .filter(|extension| !extension.is_empty())
        .collect();
    forget_errors(gl);

    let has_debug = version >= if is_es { (3, 2) } else { (4, 3) }
        || extensions
            .iter()
            .any(|extension| extension == b"GL_KHR_debug");
    let label = if is_es { "OPENGL ES " } else { "OPENGL " };
    let text = format!("{label}context: {}.{}", version.0, version.1);
    log(&text, b"");
    log(" KHR_debug:    ", if has_debug { b"yes" } else { b"no" });
    log("GL vendor:   ", &gl.string(name::VENDOR));
    log("GL renderer: ", &gl.string(name::RENDERER));
    log("GL version:  ", &gl.string(name::VERSION));
    log("GL shading:  ", &gl.string(name::SHADING_LANGUAGE_VERSION));
    log("GL exts:     ", &extensions.join(&b' '));
    version
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_matrix_is_flat_when_it_only_moves_on_the_screen() {
        let mut matrix = Transform::IDENTITY;
        matrix.translate([10.0, 20.0, 0.0]);
        matrix.rotate_z(0.5);
        assert!(is_flat(&matrix));
        matrix.translate([0.0, 0.0, 1.0]);
        assert!(!is_flat(&matrix));
    }

    #[test]
    fn names_the_driver() {
        assert_eq!(api_name(true, (3, 2)), "OPENGL ES 3.2");
        assert_eq!(api_name(false, (4, 6)), "OPENGL 4.6");
    }
}
