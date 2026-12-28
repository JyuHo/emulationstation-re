//! The large pictures, such as those of the videos: they go through buffers, so that ES does not wait for the card.

use super::api::{name, Gl, Host, Level, Mapping, Transfer};
use super::forget_errors;

/// A smaller picture goes directly to its texture.
pub const LARGE: usize = 256 * 1024;

#[derive(Debug)]
struct Slot<Fence> {
    buffer: u32,
    /// Until the card has read it
    fence: Option<Fence>,
    capacity: usize,
}

/// Three pictures can be on their way.
#[derive(Debug)]
pub struct Pixels<Fence>([Slot<Fence>; 3]);

impl<Fence> Pixels<Fence> {
    pub fn new(gl: &impl Gl<Fence = Fence>) -> Self {
        let mut buffers = [0; 3];
        gl.new_buffers(&mut buffers);
        Self(buffers.map(|buffer| Slot {
            buffer,
            fence: None,
            capacity: 0,
        }))
    }

    pub fn delete(&mut self, gl: &impl Gl<Fence = Fence>) {
        for slot in &mut self.0 {
            if let Some(fence) = slot.fence.take() {
                gl.delete_fence(fence);
            }
        }
        let buffers = self.0.iter().map(|slot| slot.buffer);
        let buffers: Vec<_> = buffers.filter(|buffer| *buffer != 0).collect();
        if !buffers.is_empty() {
            gl.delete_buffers(&buffers);
        }
    }

    /// Fills the texture that is bound. Returns whether it could: the direct way is better than waiting for a buffer.
    pub fn send(
        &mut self,
        gl: &impl Gl<Fence = Fence>,
        host: &impl Host,
        size: [u32; 2],
        pixels: &[u8],
    ) -> bool {
        let mut slots = self.0.iter_mut();
        let Some(slot) = slots.find_map(|slot| slot.is_free(gl, host).then_some(slot)) else {
            return false;
        };
        gl.bind_buffer(name::PIXEL_UNPACK_BUFFER, slot.buffer);
        if slot.capacity < pixels.len() {
            gl.new_storage(name::PIXEL_UNPACK_BUFFER, pixels.len());
            slot.capacity = pixels.len();
        }
        let mapping = gl.map_pixels(pixels);
        if mapping == Mapping::Written {
            gl.texture_pixels([0, 0, size[0], size[1]], name::RGBA, None);
            slot.fence = gl.new_fence();
            if slot.fence.is_none() {
                // The card can still read it: it needs a new memory the next time
                slot.capacity = 0;
            }
        }
        gl.bind_buffer(name::PIXEL_UNPACK_BUFFER, 0);
        if mapping == Mapping::Refused {
            forget_errors(gl);
        }
        mapping == Mapping::Written
    }
}

impl<Fence> Slot<Fence> {
    fn is_free(&mut self, gl: &impl Gl<Fence = Fence>, host: &impl Host) -> bool {
        if self.buffer == 0 {
            return false;
        }
        let Some(fence) = self.fence.take() else {
            return true;
        };
        match gl.fence_state(&fence) {
            Transfer::Running => {
                self.fence = Some(fence);
                return false;
            }
            Transfer::Done => {}
            Transfer::Failed => {
                let text = b"OpenGL ES 3.0 pixel upload fence wait failed; orphaning the slot";
                host.log(Level::Warning, text);
                forget_errors(gl);
                self.capacity = 0;
            }
        }
        gl.delete_fence(fence);
        true
    }
}
