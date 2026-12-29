//! The programs of the graphics card: the two parts of a shader, and the values that ES and the themes give them.

use super::api::{name, Gl, Host, Level};
use super::Screen;
use crate::numbers::{to_float, to_integer};
use crate::quads::Corner;
use crate::shaders::{code, four_numbers};
use crate::text::until_zero;
use std::collections::BTreeMap;
use std::mem::offset_of;

/// The values that a theme gives to the shaders, by name.
pub type Parameters<'a> = BTreeMap<&'a [u8], &'a [u8]>;

/// The line that starts the code of the shaders.
pub const VERSION: &str = "#version 330 core\n";
pub const VERSION_ES: &str = "#version 300 es\n";
const VERSION_OLD: &str = "#version 100\n";

/// A value that ES gives to a program. `NOWHERE` is for those that its code does not ask for.
#[derive(Debug)]
struct Uniform<T> {
    place: i32,
    sent: Option<T>,
}

const NOWHERE: i32 = -1;

impl<T> Default for Uniform<T> {
    fn default() -> Self {
        Self {
            place: NOWHERE,
            sent: None,
        }
    }
}

impl<T: Copy + PartialEq> Uniform<T> {
    fn at(place: i32) -> Self {
        Self { place, sent: None }
    }

    fn set(&mut self, value: T, send: impl FnOnce(i32, T)) {
        if self.place != NOWHERE && self.sent != Some(value) {
            self.sent = Some(value);
            send(self.place, value);
        }
    }
}

/// A value that only the theme knows.
#[derive(Debug)]
struct Custom {
    place: i32,
    kind: u32,
    sent: Sent,
}

#[derive(Debug, PartialEq, Eq)]
enum Sent {
    Nothing,
    Zero,
    Value(Vec<u8>),
}

#[derive(Debug, Default)]
struct Uniforms {
    matrix: Uniform<[f32; 16]>,
    saturation: Uniform<f32>,
    corner_radius: Uniform<f32>,
    texture_size: Uniform<[f32; 2]>,
    input_size: Uniform<[f32; 2]>,
    output_size: Uniform<[f32; 2]>,
    output_offset: Uniform<[f32; 2]>,
    resolution: Uniform<[f32; 2]>,
    frame: Uniform<i32>,
    direction: Uniform<i32>,
    texture: Uniform<i32>,
}

/// The names that are not for the theme.
const BUILT_IN: [&str; 24] = [
    "COLOR",
    "FrameCount",
    "FrameDirection",
    "InputSize",
    "MVPMatrix",
    "OutputOffset",
    "OutputSize",
    "Resolution",
    "TexCoord",
    "Texture",
    "TextureSize",
    "VertexCoord",
    "colorVertex",
    "es_cornerRadius",
    "inputSize",
    "outputOffset",
    "outputSize",
    "positionVertex",
    "resolution",
    "saturation",
    "texCoordVertex",
    "textureSampler",
    "textureSize",
    "u_tex",
];

/// What a shader draws, for `Program::set`.
pub struct Look {
    pub saturation: f32,
    pub corner_radius: f32,
    /// When it is known
    pub texture_size: Option<[f32; 2]>,
    pub output_size: [f32; 2],
    pub output_offset: [f32; 2],
}

/// The default one does not exist for the driver: nothing is drawn with it.
#[derive(Debug, Default)]
pub struct Program {
    id: u32,
    shaders: [u32; 2],
    vertex_array: u32,
    /// Where the corners give their place, their color, and their place in the texture
    attributes: [Option<u32>; 3],
    uniforms: Uniforms,
    custom: BTreeMap<Vec<u8>, Custom>,
}

/// The part of a shader that cannot be compiled.
enum Failed {
    Vertex,
    Fragment,
}

fn log_text(kind: &str, state: &str, log: &[u8]) -> Vec<u8> {
    [
        b"GLSL ",
        kind.as_bytes(),
        b" ",
        state.as_bytes(),
        b"\n",
        log,
    ]
    .concat()
}

/// What the driver says of something that it accepted.
fn log_accepted(host: &impl Host, kind: &str, log: &[u8]) {
    let has = |word: &[u8]| log.windows(word.len()).any(|place| place == word);
    if has(b"WARNING") || has(b"warning") || has(b"Warning") {
        host.log(Level::Warning, &log_text(kind, "Warning", log));
    } else {
        host.log(Level::Info, &log_text(kind, "Message", log));
    }
}

/// One part of a shader, or 0.
pub fn compile(gl: &impl Gl, host: &impl Host, kind: u32, code: &[u8]) -> u32 {
    let shader = gl.new_shader(kind);
    gl.compile(shader, until_zero(code));
    let is_compiled = gl.shader_value(shader, name::COMPILE_STATUS) != 0;
    let length = gl.shader_value(shader, name::INFO_LOG_LENGTH);
    if length > 1 {
        let kind = if kind == name::FRAGMENT_SHADER {
            "Fragment Compile"
        } else {
            "Vertex Compile"
        };
        let log = gl.shader_log(shader, length);
        if is_compiled {
            log_accepted(host, kind, &log);
        } else {
            host.log(Level::Error, &log_text(kind, "Error", &log));
        }
    }
    if is_compiled {
        shader
    } else {
        gl.delete_shader(shader);
        0
    }
}

fn compile_file(
    gl: &impl Gl,
    host: &impl Host,
    file: &[u8],
    version: &str,
) -> Result<[u32; 2], Failed> {
    let compile = |kind, part| compile(gl, host, kind, &code(file, part, version.as_bytes()));
    let vertex = compile(name::VERTEX_SHADER, b"#define VERTEX");
    if vertex == 0 {
        return Err(Failed::Vertex);
    }
    let fragment = compile(name::FRAGMENT_SHADER, b"#define FRAGMENT");
    if fragment == 0 {
        gl.delete_shader(vertex);
        return Err(Failed::Fragment);
    }
    Ok([vertex, fragment])
}

impl Program {
    /// Reads the shader of a theme or of a resource.
    pub fn load(gl: &impl Gl, host: &impl Host, path: &[u8], version: &str) -> Option<Self> {
        let file = host.resource(path)?;
        let has_version = file.windows(8).any(|word| word == b"#version");
        let shaders = match compile_file(gl, host, &file, version) {
            Err(_) if !has_version => {
                // The shaders of the themes made for OpenGL ES 2 often do not give their version
                let text = b"Retrying legacy GLSL ES 1.00 shader under OpenGL ES 3.0: ";
                host.log(Level::Warning, &[text, path].concat());
                compile_file(gl, host, &file, VERSION_OLD)
            }
            shaders => shaders,
        };
        let error: &[u8] = match shaders {
            Ok(shaders) => return Self::link(gl, host, shaders),
            Err(Failed::Vertex) => b"Failed to compile GLSL VERTEX shader : ",
            Err(Failed::Fragment) => b"Failed to compile GLSL FRAGMENT shader : ",
        };
        host.log(Level::Error, &[error, path].concat());
        None
    }

    /// The program keeps its two shaders until it is deleted.
    pub fn link(gl: &impl Gl, host: &impl Host, shaders: [u32; 2]) -> Option<Self> {
        let id = gl.new_program();
        for shader in shaders {
            gl.attach(id, shader);
        }
        gl.link(id);
        let is_linked = gl.program_value(id, name::LINK_STATUS) != 0;
        let length = gl.program_value(id, name::INFO_LOG_LENGTH);
        if length > 1 {
            let log = gl.program_log(id, length);
            if is_linked {
                log_accepted(host, "Link (Texture)", &log);
            } else {
                host.log(Level::Error, &log_text("Link (Texture)", "Error", &log));
            }
        }
        if !is_linked {
            gl.delete_program(id);
            delete_shaders(gl, shaders);
            return None;
        }
        Some(Self {
            id,
            shaders,
            vertex_array: 0,
            attributes: attributes(gl, id),
            uniforms: Uniforms::of(gl, id),
            custom: custom(gl, id),
        })
    }

    pub fn delete(&mut self, gl: &impl Gl) {
        if self.vertex_array != 0 {
            gl.delete_vertex_array(self.vertex_array);
        }
        if self.id != 0 {
            delete_shaders(gl, self.shaders);
            gl.delete_program(self.id);
        }
        *self = Self::default();
    }

    /// `corners`: the memory of the corners, and the one of the indices of the triangles.
    pub fn select(&mut self, gl: &impl Gl, corners: [u32; 2]) {
        gl.use_program(self.id);
        // The only texture that is used is the first one
        self.uniforms
            .texture
            .set(0, |place, unit| gl.set_integer(place, unit));

        if self.vertex_array != 0 {
            gl.bind_vertex_array(self.vertex_array);
            return;
        }
        self.vertex_array = gl.new_vertex_array();
        gl.bind_vertex_array(self.vertex_array);
        gl.bind_buffer(name::ARRAY_BUFFER, corners[0]);
        // The array keeps this one
        gl.bind_buffer(name::ELEMENT_ARRAY_BUFFER, corners[1]);
        let texture = offset_of!(Corner, place) + 2 * size_of::<f32>();
        let values = [
            (2, name::FLOAT, offset_of!(Corner, place)),
            (4, name::UNSIGNED_BYTE, offset_of!(Corner, color)),
            (2, name::FLOAT, texture),
        ];
        for (attribute, (count, kind, offset)) in self.attributes.into_iter().zip(values) {
            if let Some(attribute) = attribute {
                gl.vertex_values(attribute, count, kind, offset);
            }
        }
    }

    pub fn unselect(gl: &impl Gl) {
        gl.bind_vertex_array(0);
        gl.use_program(0);
    }

    pub fn knows_corners(&self) -> bool {
        self.uniforms.corner_radius.place != NOWHERE
    }

    pub fn set_matrix(&mut self, gl: &impl Gl, matrix: &[f32; 16]) {
        let send = |place, matrix: [f32; 16]| gl.set_matrix(place, &matrix);
        self.uniforms.matrix.set(*matrix, send);
    }

    pub fn set_colors(&mut self, gl: &impl Gl, saturation: f32, corner_radius: f32) {
        let send = |place, value| gl.set_float(place, value);
        self.uniforms.saturation.set(saturation, send);
        self.uniforms.corner_radius.set(corner_radius, send);
    }

    /// Everything but what the theme gives.
    pub fn set(&mut self, gl: &impl Gl, look: &Look, screen: &Screen) {
        self.set_colors(gl, look.saturation, look.corner_radius);
        let uniforms = &mut self.uniforms;
        let send = |place, value| gl.set_two(place, value);
        if let Some(size) = look.texture_size {
            uniforms.texture_size.set(size, send);
            uniforms.input_size.set(size, send);
        }
        uniforms.output_size.set(look.output_size, send);
        uniforms.output_offset.set(look.output_offset, send);
        let resolution = [screen.width as f32, screen.height as f32];
        uniforms.resolution.set(resolution, send);
        uniforms
            .direction
            .set(1, |place, value| gl.set_integer(place, value));
        uniforms
            .frame
            .set(screen.frame, |place, value| gl.set_integer(place, value));
    }

    /// The values of the theme. Those that it does not give are 0.
    pub fn set_custom(&mut self, gl: &impl Gl, parameters: &Parameters) {
        for (name, custom) in &mut self.custom {
            if !parameters.contains_key(name.as_slice()) && custom.sent != Sent::Zero {
                custom.sent = Sent::Zero;
                custom.send(gl, b"0");
            }
        }
        for (name, value) in parameters {
            let Some(custom) = self.custom.get_mut(*name) else {
                continue;
            };
            if !matches!(&custom.sent, Sent::Value(sent) if sent == value) {
                custom.sent = Sent::Value(value.to_vec());
                custom.send(gl, value);
            }
        }
    }
}

impl Custom {
    fn send(&self, gl: &impl Gl, value: &[u8]) {
        match self.kind {
            name::INT => gl.set_integer(self.place, to_integer(value)),
            name::FLOAT => gl.set_float(self.place, to_float(value)),
            name::BOOL => {
                let is_true = matches!(value.first(), Some(b'1' | b't' | b'T' | b'y' | b'Y'));
                gl.set_integer(self.place, i32::from(is_true));
            }
            name::FLOAT_VEC2 => gl.set_two(self.place, two_numbers(value)),
            name::FLOAT_VEC4 => gl.set_four(self.place, four_numbers(value)),
            _ => {}
        }
    }
}

/// Two numbers, or one for both.
fn two_numbers(text: &[u8]) -> [f32; 2] {
    match text.iter().position(|byte| *byte == b' ') {
        Some(blank) => [to_float(&text[..blank]), to_float(&text[blank..])],
        None => [to_float(text); 2],
    }
}

fn delete_shaders(gl: &impl Gl, shaders: [u32; 2]) {
    for shader in shaders.into_iter().filter(|shader| *shader != 0) {
        gl.delete_shader(shader);
    }
}

/// The shaders made for RetroArch and those of ES do not use the same names.
fn attributes(gl: &impl Gl, program: u32) -> [Option<u32>; 3] {
    [
        ["VertexCoord", "positionVertex"],
        ["COLOR", "colorVertex"],
        ["TexCoord", "texCoordVertex"],
    ]
    .map(|names| {
        let mut places = names.iter().map(|name| gl.attribute(program, name));
        places.find_map(|place| u32::try_from(place).ok())
    })
}

impl Uniforms {
    fn of(gl: &impl Gl, program: u32) -> Self {
        fn first<T: Copy + PartialEq>(gl: &impl Gl, program: u32, names: &[&str]) -> Uniform<T> {
            let mut places = names
                .iter()
                .map(|name| gl.uniform(program, name.as_bytes()));
            Uniform::at(places.find(|place| *place != NOWHERE).unwrap_or(NOWHERE))
        }
        Self {
            matrix: first(gl, program, &["MVPMatrix"]),
            texture_size: first(gl, program, &["TextureSize", "textureSize"]),
            output_size: first(gl, program, &["OutputSize", "outputSize"]),
            output_offset: first(gl, program, &["OutputOffset", "outputOffset"]),
            input_size: first(gl, program, &["InputSize", "inputSize"]),
            resolution: first(gl, program, &["Resolution", "resolution"]),
            saturation: first(gl, program, &["saturation"]),
            corner_radius: first(gl, program, &["es_cornerRadius"]),
            texture: first(gl, program, &["u_tex", "textureSampler", "Texture"]),
            frame: first(gl, program, &["FrameCount"]),
            direction: first(gl, program, &["FrameDirection"]),
        }
    }
}

fn custom(gl: &impl Gl, program: u32) -> BTreeMap<Vec<u8>, Custom> {
    let count = u32::try_from(gl.program_value(program, name::ACTIVE_UNIFORMS)).unwrap_or(0);
    (0..count)
        .map(|index| gl.active_uniform(program, index))
        .filter(|(name, _)| {
            let name = name.as_slice();
            !BUILT_IN.iter().any(|known| known.as_bytes() == name)
        })
        .map(|(name, kind)| {
            let place = gl.uniform(program, &name);
            let sent = Sent::Nothing;
            (name, Custom { place, kind, sent })
        })
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_value_is_given_once() {
        let mut given = Vec::new();
        let mut uniform = Uniform::at(3);
        for value in [1, 1, 2, 2, 1] {
            uniform.set(value, |place, value| given.push((place, value)));
        }
        assert_eq!(given, [(3, 1), (3, 2), (3, 1)]);
        Uniform::default().set(1, |_, _| panic!("the shader does not ask for it"));
    }

    #[test]
    fn reads_two_numbers() {
        assert_eq!(two_numbers(b"1.5 -2"), [1.5, -2.0]);
        assert_eq!(two_numbers(b"4"), [4.0, 4.0]);
        assert_eq!(two_numbers(b""), [0.0, 0.0]);
    }
}
