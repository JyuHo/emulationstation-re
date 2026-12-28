//! The textures.

use super::api::{name, Gl, Host, Level};
use super::pixels::LARGE;
use super::Renderer;
use crate::quads::Texture;

/// As `Renderer::Texture::Type`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub enum Kind {
    Color,
    /// Only how opaque it is: the letters
    Alpha,
}

impl Kind {
    fn format(self) -> u32 {
        match self {
            Self::Color => name::RGBA,
            Self::Alpha => name::RED,
        }
    }

    fn storage(self) -> u32 {
        match self {
            Self::Color => name::RGBA8,
            Self::Alpha => name::R8,
        }
    }

    pub fn bytes(self) -> usize {
        match self {
            Self::Color => 4,
            Self::Alpha => 1,
        }
    }
}

#[derive(Clone, Copy, Debug)]
pub struct Info {
    pub size: [u32; 2],
    kind: Kind,
    /// The texture, then the smaller ones made from it
    levels: u32,
    memory: usize,
}

/// A texture that does not exist yet.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct New {
    pub kind: Kind,
    /// The pixels are mixed when it is drawn larger
    pub is_smooth: bool,
    pub is_repeated: bool,
    /// With smaller textures, for when it is drawn smaller
    pub has_levels: bool,
    pub size: [u32; 2],
}

fn area([width, height]: [u32; 2]) -> usize {
    width as usize * height as usize
}

impl<G: Gl, H: Host> Renderer<G, H> {
    fn error(&self, text: &str) {
        self.host.log(Level::Error, text.as_bytes());
    }

    /// `pixels`: from the top, for all of the texture. Returns 0 if it cannot be done.
    pub fn create_texture(&mut self, new: New, pixels: Option<&[u8]>) -> u32 {
        self.flush();
        let New { kind, size, .. } = new;
        if size.contains(&0) {
            self.error("CreateTexture error: texture dimensions must be non-zero");
            return 0;
        }
        let texture = self.gl.new_texture();
        if texture == 0 {
            self.error("CreateTexture error: glGenTextures failed ");
            return 0;
        }
        self.bind(0);
        self.bind(texture);

        let wrap = if new.is_repeated {
            name::REPEAT
        } else {
            name::CLAMP_TO_EDGE
        };
        let smaller = if new.has_levels {
            name::LINEAR_MIPMAP_LINEAR
        } else {
            name::LINEAR
        };
        let larger = if new.is_smooth {
            name::LINEAR
        } else {
            name::NEAREST
        };
        let levels = if new.has_levels {
            size[0].max(size[1]).ilog2() + 1
        } else {
            1
        };

        let gl = &self.gl;
        gl.texture_parameter(name::TEXTURE_WRAP_S, wrap);
        gl.texture_parameter(name::TEXTURE_WRAP_T, wrap);
        gl.texture_parameter(name::TEXTURE_MIN_FILTER, smaller);
        gl.texture_parameter(name::TEXTURE_MAG_FILTER, larger);
        super::forget_errors(gl);
        gl.texture_storage(levels, kind.storage(), size);
        gl.bind_buffer(name::PIXEL_UNPACK_BUFFER, 0);
        let place = [0, 0, size[0], size[1]];
        match pixels {
            Some(_) => gl.texture_pixels(place, kind.format(), pixels),
            // The letters are added one by one, around them it has to be empty
            None if kind == Kind::Alpha => {
                gl.texture_pixels(place, kind.format(), Some(&vec![0; area(size)]));
            }
            None => {}
        }
        if new.has_levels && pixels.is_some() {
            gl.make_mipmaps();
        }
        if gl.error() != name::NO_ERROR {
            self.error("CreateTexture error: immutable texture allocation or upload failed");
            self.bind(0);
            self.gl.delete_textures(&[texture]);
            return 0;
        }

        let level = |level: u32| size.map(|size| (size >> level).max(1));
        let memory = (0..levels)
            .map(|index| area(level(index)) * kind.bytes())
            .sum();
        let info = Info {
            size,
            kind,
            levels,
            memory,
        };
        self.textures.insert(texture, info);
        self.bound_info = Some(info);
        texture
    }

    pub fn destroy_texture(&mut self, texture: u32) {
        if texture == 0 {
            return;
        }
        if !self.textures.contains_key(&texture) {
            let text = format!("DestroyTexture ignored unknown or stale texture {texture}");
            self.host.log(Level::Warning, text.as_bytes());
            return;
        }
        // Some rectangles that wait can use it
        self.flush();
        if self.bound == texture {
            self.bind(0);
        }
        self.textures.remove(&texture);
        self.gl.delete_textures(&[texture]);
    }

    /// `place`: x, y, width and height. Without pixels, what the texture has there is not known any more.
    pub fn update_texture(
        &mut self,
        texture: u32,
        kind: Kind,
        place: [u32; 4],
        pixels: Option<&[u8]>,
    ) {
        let Some(info) = self.textures.get(&texture).copied() else {
            self.error(&format!("UpdateTexture error: unknown texture {texture}"));
            return;
        };
        if info.kind != kind {
            self.error("UpdateTexture error: texture format does not match its allocation");
            return;
        }
        let [x, y, width, height] = place;
        let is_inside =
            |start: u32, size, whole| start.checked_add(size).is_some_and(|end| end <= whole);
        if !is_inside(x, width, info.size[0]) || !is_inside(y, height, info.size[1]) {
            self.error("UpdateTexture error: update region exceeds texture allocation");
            return;
        }
        self.flush();
        self.bind(texture);

        let is_whole = place == [0, 0, info.size[0], info.size[1]];
        let large =
            pixels.filter(|pixels| kind == Kind::Color && is_whole && pixels.len() >= LARGE);
        let is_sent = large.is_some_and(|large| {
            let pixels = &mut self.pixels;
            pixels.send(&self.gl, &self.host, info.size, large)
        });
        if is_sent {
            self.counters.pixel_buffers += 1;
        } else {
            self.counters.direct_pixels += u64::from(large.is_some());
            self.gl.bind_buffer(name::PIXEL_UNPACK_BUFFER, 0);
            self.gl.texture_pixels(place, kind.format(), pixels);
        }
        if info.levels > 1 {
            self.gl.make_mipmaps();
        }
        self.bind(0);
    }

    /// What is drawn next uses this texture, or only colors for 0.
    pub fn bind(&mut self, texture: u32) {
        if self.bound != texture {
            self.flush();
            self.gl.bind_texture(texture);
            self.bound = texture;
            self.bound_info = self.textures.get(&texture).copied();
        }
    }

    pub(super) fn bound_kind(&self) -> Texture {
        match self.bound_info {
            _ if self.bound == 0 => Texture::None,
            None => Texture::Missing,
            Some(info) if info.kind == Kind::Alpha => Texture::Alpha,
            Some(_) => Texture::Color,
        }
    }

    /// In bytes, for all the textures.
    pub fn memory(&self) -> usize {
        self.textures.values().map(|info| info.memory).sum()
    }
}
