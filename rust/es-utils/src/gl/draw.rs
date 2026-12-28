//! What the components draw.

use super::api::{name, Gl, Host};
use super::program::{Look, Parameters};
use super::state::Blend;
use super::{default_shaders, is_flat, Renderer};
use crate::frame_probe::Vertex;
use crate::geometry::round_rect;
use crate::quads::{drawn_size, Texture};

/// The shader of a theme, and the values that the theme gives it.
pub struct Shader<'a> {
    pub path: &'a [u8],
    pub parameters: Parameters<'a>,
}

pub(super) fn vertex(x: f32, y: f32, color: u32) -> Vertex {
    Vertex {
        place: [x, y, 0.0, 0.0],
        color,
        saturation: 1.0,
        corner_radius: 0.0,
        shader: std::ptr::null(),
    }
}

/// `color` is as in the themes: OpenGL reads its bytes from the other side.
pub(super) fn round(place: [f32; 4], radius: f32, color: u32) -> Vec<Vertex> {
    let mut vertices = Vec::new();
    round_rect(place, radius, |x, y| {
        vertices.push(vertex(x, y, color.swap_bytes()));
    });
    vertices
}

/// A rectangle inside another one.
fn inside([x, y, width, height]: [f32; 4], border: f32) -> [f32; 4] {
    let less = |size: f32| size - border - border;
    [x + border, y + border, less(width), less(height)]
}

impl<G: Gl, H: Host> Renderer<G, H> {
    pub fn draw_lines(&mut self, vertices: &[Vertex], blend: Blend) {
        self.flush();
        let range = self.upload(vertices);
        self.use_program(Some(default_shaders::PLAIN));
        self.draw_range(name::LINES, range, blend);
    }

    fn draw_plain(&mut self, [x, y, width, height]: [f32; 4], color: u32) {
        let (right, bottom) = (x + width, y + height);
        let corners = [(x, y), (x, bottom), (right, y), (right, bottom)];
        let vertices = corners.map(|(x, y)| vertex(x, y, color.swap_bytes()));
        self.bind(0);
        self.draw_strip(&vertices, Blend::ALPHA, true, None);
    }

    /// `radius`: of the corners. The colors are as in the themes.
    pub fn draw_rectangle(
        &mut self,
        place: [f32; 4],
        [fill, border_color]: [u32; 2],
        border: f32,
        radius: f32,
    ) {
        if radius != 0.0 {
            self.draw_round(place, [fill, border_color], border, radius);
            return;
        }
        if fill != 0 {
            self.draw_plain(inside(place, border), fill);
        }
        if border_color != 0 && border > 0.0 {
            let [x, y, width, height] = place;
            let inner = y + border;
            let sides = [
                [x, y, width, border],
                [x + width - border, inner, border, height - border],
                [x, y + height - border, width - border, border],
                [x, inner, border, height - border - border],
            ];
            for side in sides {
                self.draw_plain(side, border_color);
            }
        }
    }

    fn draw_round(&mut self, place: [f32; 4], colors: [u32; 2], border: f32, radius: f32) {
        let is_visible = |color: u32| color & 0xFF != 0;
        self.flush();
        self.bind(0);
        self.use_program(Some(default_shaders::PLAIN));

        let inner = round(inside(place, border), radius, colors[0]);
        if is_visible(colors[0]) {
            let range = self.upload(&inner);
            self.draw_range(name::TRIANGLE_FAN, range, Blend::ALPHA);
        }
        if is_visible(colors[1]) && border > 0.0 {
            // Everything but the inside
            self.set_stencil(&inner);
            self.gl.stencil_function(name::NOTEQUAL);
            let range = self.upload(&round(place, radius, colors[1]));
            self.draw_range(name::TRIANGLE_FAN, range, Blend::ALPHA);
            self.disable_stencil();
        }
        self.state.set_blend(&self.gl, None);
    }

    /// `has_changed`: it is not the strip that was drawn just before.
    pub fn draw_strip(
        &mut self,
        vertices: &[Vertex],
        blend: Blend,
        has_changed: bool,
        shader: Option<&Shader>,
    ) {
        let Some(first) = vertices.first() else {
            return;
        };
        if is_flat(&self.world) && self.queue(vertices, blend) {
            return;
        }
        self.flush();
        let range = self.upload_strip(vertices, has_changed);
        if range.is_none() {
            return;
        }

        let kind = self.bound_kind();
        let is_simple = shader.is_none() && first.saturation == 1.0 && first.corner_radius == 0.0;
        if kind == Texture::None {
            self.use_program(Some(default_shaders::PLAIN));
        } else if kind == Texture::Alpha && shader.is_none() {
            self.use_program(Some(default_shaders::ALPHA));
        } else if is_simple {
            self.use_program(Some(default_shaders::TEXTURE));
        } else {
            let custom = shader.and_then(|shader| self.program_of(shader.path));
            let program = custom.unwrap_or(default_shaders::FULL);
            self.use_program(Some(program));
            let look = Look {
                saturation: first.saturation,
                corner_radius: first.corner_radius,
                texture_size: self
                    .bound_info
                    .map(|info| info.size.map(|size| size as f32)),
                output_size: drawn_size(vertices).into(),
                output_offset: [first.place[0], first.place[1]],
            };
            let program = &mut self.programs[program];
            program.set(&self.gl, &look, &self.host.screen());
            if let Some(shader) = shader {
                program.set_custom(&self.gl, &shader.parameters);
            }
        }
        self.draw_range(name::TRIANGLE_STRIP, range, blend);
    }

    pub fn draw_fan(&mut self, vertices: &[Vertex], blend: Blend) {
        self.flush();
        let range = self.upload(vertices);
        let saturation = vertices.first().map_or(1.0, |first| first.saturation);
        let program = match self.bound_kind() {
            Texture::None => default_shaders::PLAIN,
            Texture::Alpha => default_shaders::ALPHA,
            _ if saturation == 1.0 => default_shaders::TEXTURE,
            _ => default_shaders::FULL,
        };
        self.use_program(Some(program));
        if program == default_shaders::FULL {
            self.programs[program].set_colors(&self.gl, saturation, 0.0);
        }
        self.draw_range(name::TRIANGLE_FAN, range, blend);
    }

    /// What is drawn next is cut by this shape.
    pub fn set_stencil(&mut self, vertices: &[Vertex]) {
        self.flush();
        let Some(range) = self.upload(vertices) else {
            return;
        };
        self.use_program(Some(default_shaders::PLAIN));

        let gl = &self.gl;
        gl.enable(name::STENCIL_TEST, true);
        gl.clear(name::STENCIL_BUFFER_BIT);
        gl.color_mask(false);
        gl.stencil_function(name::ALWAYS);
        gl.stencil_operation(name::REPLACE);
        self.state.set_blend(gl, Blend::ALPHA.factors());
        gl.draw(name::TRIANGLE_FAN, range.first, range.count);
        self.state.set_blend(gl, None);
        gl.color_mask(true);
        gl.stencil_function(name::EQUAL);
        gl.stencil_operation(name::KEEP);
    }

    pub fn disable_stencil(&mut self) {
        self.flush();
        self.gl.enable(name::STENCIL_TEST, false);
    }
}
