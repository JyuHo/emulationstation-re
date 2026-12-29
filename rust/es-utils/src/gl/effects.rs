//! The effects of the themes: a part of the screen goes through shaders, then back to the screen or to a texture.

use super::api::{name, Gl, Host, Level};
use super::files::Effect;
use super::program::{Look, Parameters};
use super::stream::Range;
use super::textures::{Kind, New};
use super::Renderer;
use crate::frame_probe::Vertex;
use crate::geometry::Transform;
use crate::shaders::{area, corners, smaller_for_blur, Area};

/// Two pictures: each shader reads one and draws in the other. They are kept from one frame to the next.
#[derive(Debug, Default)]
pub struct Targets {
    textures: [u32; 2],
    framebuffers: [u32; 2],
}

/// Its picture does not need all the pixels.
const BLUR: &[u8] = b":/shaders/blur.glsl";

/// What an effect is drawn with.
struct Pass<'a> {
    effect: &'a Effect,
    area: Area,
    textures: [u32; 2],
    /// The result is for ES, not for the screen
    is_kept: bool,
    parameters: Parameters<'a>,
}

/// The effect cannot be drawn.
struct Failed;

fn vertices(area: &Area, is_turned: bool) -> [Vertex; 4] {
    corners(area, is_turned).map(|[x, y, u, v]| {
        let round = |value: f32| (value + 0.5) as i32 as f32;
        Vertex {
            place: [round(x), round(y), u, v],
            color: u32::MAX,
            saturation: 1.0,
            corner_radius: 0.0,
            shader: std::ptr::null(),
        }
    })
}

impl<G: Gl, H: Host> Renderer<G, H> {
    /// `place`: x, y, width and height on the screen. With `is_kept`, returns a texture that belongs to the caller, or 0,
    /// and the screen does not change.
    pub fn apply_effect(
        &mut self,
        path: &[u8],
        place: [f32; 4],
        parameters: &Parameters,
        is_kept: bool,
    ) -> u32 {
        self.flush();
        let screen = self.host.screen();
        if !matches!(screen.turns, 0 | 2) {
            return 0;
        }
        let effect = self.effect_of(path);
        if effect.programs.is_empty() || !self.make_framebuffer(0) {
            return 0;
        }
        let smaller = match parameters.get(b"blur".as_slice()) {
            Some(blur) if path == BLUR && !is_kept => smaller_for_blur(blur),
            _ => 1.0,
        };
        let Some(area) = area(place, smaller) else {
            return 0;
        };

        let last = (effect.programs.len() - 1) % 2;
        let kept = is_kept.then_some(1 - last);
        let count = if effect.programs.len() > 1 || is_kept {
            2
        } else {
            1
        };
        let Some(textures) = self.targets(&area, count, kept) else {
            return 0;
        };

        // The values of the file, then those of the theme
        let of_file = effect.parameters.iter();
        let mut all: Parameters = of_file.map(|(name, value)| (&**name, &**value)).collect();
        all.extend(parameters);
        let pass = Pass {
            effect: &effect,
            area,
            textures,
            is_kept,
            parameters: all,
        };

        let (program, matrix, state) = (self.current, self.world, self.state);
        self.state.set_scissor(&self.gl, None);
        self.state.set_blend(&self.gl, None);
        self.set_matrix(&Transform::IDENTITY);
        let is_drawn = self.draw_effect(&pass).is_ok();
        if !is_drawn {
            self.gl.bind_framebuffer(name::FRAMEBUFFER, 0);
        } else if is_kept {
            self.detach();
        }
        self.bind(0);
        let kept = kept.map_or(0, |index| textures[index]);
        if !is_drawn {
            self.destroy_texture(kept);
        }

        self.set_matrix(&matrix);
        self.use_program(program);
        self.state.restore(&self.gl, &state);
        if is_drawn {
            kept
        } else {
            0
        }
    }

    fn make_framebuffer(&mut self, index: usize) -> bool {
        let framebuffer = &mut self.targets.framebuffers[index];
        if *framebuffer == 0 {
            *framebuffer = self.gl.new_framebuffer();
        }
        *framebuffer != 0
    }

    /// The textures to draw in. The one that is given to ES has to be a new one.
    fn targets(&mut self, area: &Area, count: usize, kept: Option<usize>) -> Option<[u32; 2]> {
        let size = [area.picture_width as u32, area.picture_height as u32];
        let mut textures = [0; 2];
        for index in 0..count {
            let is_kept = kept == Some(index);
            let is_ready = index == 0 || self.make_framebuffer(index);
            if is_ready {
                textures[index] = self.target(index, size, is_kept);
            }
            if textures[index] == 0 {
                // Those of the frames stay for the next time
                self.destroy_texture(kept.map_or(0, |kept| textures[kept]));
                if index > 0 {
                    let text = b"Unable to allocate OpenGL post-processing framebuffer resources";
                    self.host.log(Level::Error, text);
                    self.bind(0);
                }
                return None;
            }
        }
        Some(textures)
    }

    fn target(&mut self, index: usize, size: [u32; 2], is_kept: bool) -> u32 {
        let last = self.targets.textures[index];
        let last_size = self.textures.get(&last).map(|info| info.size);
        if !is_kept {
            if last_size == Some(size) {
                return last;
            }
            if last_size.is_some() {
                self.destroy_texture(last);
            }
        }
        let new = New {
            kind: Kind::Color,
            is_smooth: true,
            is_repeated: false,
            has_levels: false,
            size,
        };
        let texture = self.create_texture(new, None);
        if !is_kept {
            self.targets.textures[index] = texture;
        }
        texture
    }

    pub(super) fn delete_targets(&mut self) {
        let targets = std::mem::take(&mut self.targets);
        for texture in targets.textures {
            self.destroy_texture(texture);
        }
        for framebuffer in targets.framebuffers {
            if framebuffer != 0 {
                self.gl.delete_framebuffer(framebuffer);
            }
        }
    }

    /// The first shader reads what is on the screen, and each other one what the one before drew.
    fn draw_effect(&mut self, pass: &Pass) -> Result<(), Failed> {
        let screen = self.host.screen();
        let on_screen = vertices(&pass.area, screen.turns == 2);
        let in_picture = {
            let y = screen.height - pass.area.height;
            vertices(
                &Area {
                    x: 0,
                    y,
                    ..pass.area
                },
                false,
            )
        };
        let last = pass.effect.programs.len() - 1;
        let mut drawn: Option<(bool, Range)> = None;
        for (index, program) in pass.effect.programs.iter().enumerate() {
            let is_last = index == last && !pass.is_kept;
            let vertices = if is_last { &on_screen } else { &in_picture };
            let range = match drawn {
                Some((was_last, range)) if was_last == is_last => range,
                _ => self.upload(vertices).ok_or(Failed)?,
            };
            drawn = Some((is_last, range));

            let framebuffers = self.targets.framebuffers;
            self.bind(pass.textures[index % 2]);
            if index == 0 {
                self.copy_screen(pass)?;
                if pass.textures[1] != 0 {
                    self.draw_in(framebuffers[1], pass.textures[1])?;
                }
            }
            if is_last {
                self.gl.bind_framebuffer(name::FRAMEBUFFER, 0);
            } else if index > 0 {
                let target = framebuffers[(index + 1) % 2];
                self.gl.bind_framebuffer(name::DRAW_FRAMEBUFFER, target);
            }
            self.draw_pass(*program, pass, vertices, range);
        }
        Ok(())
    }

    fn draw_pass(&mut self, program: usize, pass: &Pass, vertices: &[Vertex; 4], range: Range) {
        self.use_program(Some(program));
        let corner = |index: usize| [vertices[index].place[0], vertices[index].place[1]];
        let size = [pass.area.picture_width, pass.area.picture_height];
        let look = Look {
            saturation: 1.0,
            corner_radius: 0.0,
            texture_size: Some(size.map(|size| size as f32)),
            // The last corner, as the shaders of the themes expect it
            output_size: corner(3),
            output_offset: corner(0),
        };
        let program = &mut self.programs[program];
        program.set(&self.gl, &look, &self.host.screen());
        program.set_custom(&self.gl, &pass.parameters);
        self.state.set_blend(&self.gl, None);
        self.gl.draw(name::TRIANGLE_STRIP, range.first, range.count);
    }

    fn draw_in(&self, framebuffer: u32, texture: u32) -> Result<(), Failed> {
        self.gl
            .bind_framebuffer(name::DRAW_FRAMEBUFFER, framebuffer);
        self.gl.draw_in_texture(texture);
        let status = self.gl.framebuffer_status(name::DRAW_FRAMEBUFFER);
        if status == name::FRAMEBUFFER_COMPLETE {
            return Ok(());
        }
        let text = format!("OpenGL ES 3.0 framebuffer is incomplete, status {status}");
        self.host.log(Level::Error, text.as_bytes());
        Err(Failed)
    }

    /// Copies the part of the screen to the first picture.
    fn copy_screen(&self, pass: &Pass) -> Result<(), Failed> {
        let screen = self.host.screen();
        self.gl.bind_framebuffer(name::READ_FRAMEBUFFER, 0);
        self.draw_in(self.targets.framebuffers[0], pass.textures[0])?;
        // Nothing of it is kept
        let all = [name::COLOR_ATTACHMENT0];
        self.gl.forget_framebuffer(name::DRAW_FRAMEBUFFER, &all);

        let Area {
            x, width, height, ..
        } = pass.area;
        // The window starts from the bottom, but not when it is turned
        let y = if screen.turns == 2 {
            pass.area.y
        } else {
            screen.height - pass.area.y - height
        };
        let picture = [0, 0, pass.area.picture_width, pass.area.picture_height];
        self.gl
            .copy_framebuffer([x, y, x + width, y + height], picture);
        Ok(())
    }

    /// The framebuffers must not keep a texture that does not belong to them.
    fn detach(&self) {
        for framebuffer in self.targets.framebuffers {
            self.gl
                .bind_framebuffer(name::DRAW_FRAMEBUFFER, framebuffer);
            self.gl.draw_in_texture(0);
        }
        self.gl.bind_framebuffer(name::FRAMEBUFFER, 0);
    }
}
