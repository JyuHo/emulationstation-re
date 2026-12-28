//! The corners on their way to the graphics card, and the rectangles that wait to be drawn together.

use super::api::{name, Gl, Host, Level, Mapping};
use super::state::Blend;
use super::{default_shaders, Renderer};
use crate::frame_probe::Vertex;
use crate::quads::{self, Corner, Quads, Stream, Texture, TRIANGLES};

/// Corners in the memory of the graphics card.
#[derive(Clone, Copy, Debug)]
pub struct Range {
    pub first: i32,
    pub count: i32,
    /// The memory that they are in: it is replaced when it is full
    memory: u64,
}

const RING_QUADS: u16 = (Stream::CAPACITY / 4) as u16;
/// The most rectangles that wait.
const MOST: usize = 1024;

#[derive(Debug, Default)]
pub struct Corners {
    pub buffer: u32,
    /// The indices of the triangles of all the rectangles that the memory can have, or 0
    pub indices: u32,
    ring: Stream,
    memory: u64,
    is_mapping_refused: bool,
    scratch: Vec<Corner>,
    /// The last strip, for those that are drawn again as they are
    last: Option<Range>,
}

/// Rectangles that are drawn the same way, already at their place on the screen.
#[derive(Debug)]
pub struct Batch {
    corners: Vec<Corner>,
    texture: u32,
    blend: Blend,
    kind: Texture,
}

impl Batch {
    pub fn new() -> Self {
        Self {
            corners: Vec::with_capacity(MOST * 4),
            texture: 0,
            blend: Blend::ALPHA,
            kind: Texture::None,
        }
    }
}

impl Corners {
    pub fn new(gl: &impl Gl, host: &impl Host) -> Self {
        let mut buffer = [0];
        gl.new_buffers(&mut buffer);
        gl.bind_buffer(name::ARRAY_BUFFER, buffer[0]);
        Self {
            buffer: buffer[0],
            indices: indices(gl, host),
            ..Self::default()
        }
    }

    pub fn delete(&mut self, gl: &impl Gl) {
        for buffer in [self.indices, self.buffer] {
            if buffer != 0 {
                gl.delete_buffers(&[buffer]);
            }
        }
        *self = Self::default();
    }
}

fn indices(gl: &impl Gl, host: &impl Host) -> u32 {
    let mut buffer = [0];
    gl.new_buffers(&mut buffer);
    if buffer[0] == 0 {
        let text = b"Unable to create the OpenGL ES quad index buffer; falling back to expanded quad batching";
        host.log(Level::Warning, text);
        return 0;
    }
    gl.bind_buffer(name::ELEMENT_ARRAY_BUFFER, buffer[0]);
    super::forget_errors(gl);
    let quads = (0..RING_QUADS).flat_map(|quad| TRIANGLES.map(|corner| quad * 4 + corner));
    gl.indices(&quads.collect::<Vec<_>>());
    let is_full = gl.error() != name::NO_ERROR;
    if is_full {
        let text = b"Unable to upload the OpenGL ES quad index buffer; falling back to expanded quad batching";
        host.log(Level::Warning, text);
    }
    gl.bind_buffer(name::ELEMENT_ARRAY_BUFFER, 0);
    if is_full {
        gl.delete_buffers(&buffer);
        return 0;
    }
    buffer[0]
}

impl<G: Gl, H: Host> Renderer<G, H> {
    /// Finds a place for the corners, and lets `write` fill it: in the memory of the driver if it lends it.
    fn stream(&mut self, count: usize, write: &mut dyn FnMut(&mut [Corner])) -> Option<Range> {
        let corners = &mut self.corners;
        let most = i32::MAX as usize / size_of::<Corner>();
        if count == 0 || count > most || corners.buffer == 0 {
            return None;
        }
        let gl = &self.gl;
        gl.bind_buffer(name::ARRAY_BUFFER, corners.buffer);
        let (first, is_new) = corners.ring.reserve(count);
        if is_new {
            // The card can still read the memory that was used until now
            let bytes = corners.ring.capacity * size_of::<Corner>();
            gl.new_storage(name::ARRAY_BUFFER, bytes);
            corners.memory += 1;
            self.counters.new_memories += 1;
        }

        let mapping = if corners.is_mapping_refused {
            Mapping::Lost
        } else {
            gl.map_corners(first, count, write)
        };
        if mapping == Mapping::Refused {
            super::forget_errors(gl);
            let text = b"OpenGL ES 3.0 stream buffer mapping failed; using glBufferSubData";
            self.host.log(Level::Warning, text);
            corners.is_mapping_refused = true;
        }
        if mapping != Mapping::Written {
            corners.scratch.resize(count, Corner::default());
            write(&mut corners.scratch);
            gl.put_corners(first, &corners.scratch);
        }
        Some(Range {
            first: first as i32,
            count: count as i32,
            memory: corners.memory,
        })
    }

    pub(super) fn upload(&mut self, vertices: &[Vertex]) -> Option<Range> {
        self.stream(vertices.len(), &mut |corners| {
            for (corner, vertex) in corners.iter_mut().zip(vertices) {
                *corner = vertex.into();
            }
        })
    }

    /// The corners of a strip, that can still be there from the last time.
    pub(super) fn upload_strip(&mut self, vertices: &[Vertex], has_changed: bool) -> Option<Range> {
        let is_there = |range: &Range| {
            range.memory == self.corners.memory && range.count as usize == vertices.len()
        };
        let last = self
            .corners
            .last
            .filter(|last| !has_changed && is_there(last));
        if last.is_some() {
            return last;
        }
        let range = self.upload(vertices);
        if range.is_some() {
            self.corners.last = range;
        }
        range
    }

    pub(super) fn draw_range(&mut self, mode: u32, range: Option<Range>, blend: Blend) {
        self.counters.draws += 1;
        if let Some(range) = range {
            self.state.set_blend(&self.gl, blend.factors());
            self.gl.draw(mode, range.first, range.count);
        }
    }

    /// Draws the rectangles that wait.
    pub(super) fn flush(&mut self) {
        if self.batch.corners.is_empty() {
            return;
        }
        let program = match self.batch.kind {
            Texture::Color => default_shaders::TEXTURE,
            Texture::Alpha => default_shaders::ALPHA,
            Texture::None | Texture::Missing => default_shaders::PLAIN,
        };
        let projection = self.projection;
        self.use_program_at(program, &projection);

        let blend = self.batch.blend;
        let mut corners = std::mem::take(&mut self.batch.corners);
        let count = corners.len() / 4;
        if self.corners.indices != 0 {
            let range = self.stream(corners.len(), &mut |out| out.copy_from_slice(&corners));
            if let Some(range) = range {
                let offset = range.first as usize / 4 * TRIANGLES.len() * size_of::<u16>();
                self.state.set_blend(&self.gl, blend.factors());
                let count = (count * TRIANGLES.len()) as i32;
                self.gl.draw_indexed(count, offset);
                self.counters.draws += 1;
                self.counters.indexed_batches += 1;
            }
        } else {
            let range = self.stream(count * TRIANGLES.len(), &mut |out| {
                quads::write_triangles(&corners, out);
            });
            self.draw_range(name::TRIANGLES, range, blend);
        }
        self.counters.single_quads += u64::from(count == 1);
        self.counters.batches += 1;
        corners.clear();
        self.batch.corners = corners;
    }

    /// Makes the rectangles of a strip wait. Returns whether they can.
    pub(super) fn queue(&mut self, vertices: &[Vertex], blend: Blend) -> bool {
        let kind = self.bound_kind();
        let Some(quads) = quads::waiting(vertices, kind) else {
            return false;
        };
        let texture = self.bound;
        let batch = &self.batch;
        if (batch.texture, batch.blend, batch.kind) != (texture, blend, kind) {
            self.flush();
        }
        self.batch.texture = texture;
        self.batch.blend = blend;
        self.batch.kind = kind;
        self.counters.quads += quads.count as u64;

        let matrix = self.world.0;
        let mut vertices = vertices;
        while !vertices.is_empty() {
            let corners = &mut self.batch.corners;
            let start = corners.len();
            let count = (vertices.len() / quads.step).min(MOST - start / 4);
            let (now, later) = vertices.split_at(count * quads.step);
            corners.resize(start + count * 4, Corner::default());
            quads::put(
                &matrix,
                now,
                Quads { count, ..quads },
                &mut corners[start..],
            );
            vertices = later;
            if self.batch.corners.len() >= MOST * 4 {
                self.flush();
            }
        }
        // It cannot be drawn again from there
        self.corners.last = None;
        true
    }
}
