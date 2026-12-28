//! The frames that are not drawn, because the screen already shows them.
//!
//! The components are first gone through without the graphics card: what they would draw only makes a fingerprint of the
//! frame. When it is the one of the last frame, there is nothing to draw. What the fingerprint cannot tell, such as a new
//! picture of a video or a shader that moves by itself, asks for a new frame.

/// A corner of what is drawn, as `Renderer::Vertex`.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Vertex {
    /// On the screen, then in the texture
    pub place: [f32; 4],
    pub color: u32,
    pub saturation: f32,
    pub corner_radius: f32,
    /// The one of the theme, that C++ reads
    pub shader: *const std::ffi::c_void,
}

/// What the renderer knows of the frames.
#[derive(Debug, Default)]
pub struct FrameProbe {
    /// The fingerprint of the frame that is gone through, and the one of the last frame
    current: u64,
    shown: u64,
    /// The number of the last frame of the main loop, if there was one
    shown_frame: Option<i32>,
    is_probing: bool,
    is_new: bool,
}

/// FNV-1a, by words.
const SEED: u64 = 0xcbf2_9ce4_8422_2325;
const PRIME: u64 = 0x0100_0000_01b3;

impl FrameProbe {
    /// Starts to go through a frame. Returns whether it is useful: a frame that is already known to be new is drawn
    /// at once. `has_changed`: something that the fingerprint cannot tell. `frame`: the number of the last frame, that is
    /// not `shown_frame` if something else was drawn, such as the splash screen.
    pub fn begin(&mut self, has_changed: bool, frame: i32) -> bool {
        self.current = SEED;
        self.is_new = has_changed || self.shown_frame != Some(frame);
        self.is_probing = !self.is_new;
        self.is_probing
    }

    /// The end of the frame. Returns whether it has to be drawn.
    pub fn end(&mut self, has_changed: bool) -> bool {
        self.is_probing = false;
        let is_new = has_changed || self.is_new || self.current != self.shown;
        self.shown = self.current;
        is_new
    }

    pub fn is_probing(&self) -> bool {
        self.is_probing
    }

    /// The window shows this frame.
    pub fn show(&mut self, frame: i32) {
        self.shown_frame = Some(frame);
    }

    /// The frame has to be drawn, whatever its fingerprint is.
    pub fn ask_for_new(&mut self) {
        self.is_new = true;
    }

    fn word(&mut self, value: u64) {
        self.current = (self.current ^ value).wrapping_mul(PRIME);
    }

    /// Something is drawn or changed. `first` and `second` are what it needs.
    pub fn step(&mut self, step: u32, first: u64, second: u64) {
        for value in [u64::from(step), first, second] {
            self.word(value);
        }
    }

    pub fn numbers(&mut self, numbers: &[f32]) {
        for number in numbers {
            self.word(u64::from(number.to_bits()));
        }
    }

    pub fn vertices(&mut self, vertices: &[Vertex]) {
        self.word(vertices.len() as u64);
        for vertex in vertices {
            self.numbers(&vertex.place);
            self.word(u64::from(vertex.color));
            self.numbers(&[vertex.saturation, vertex.corner_radius]);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn probe() -> FrameProbe {
        let mut probe = FrameProbe::default();
        probe.show(7);
        probe
    }

    fn draw(probe: &mut FrameProbe, x: f32) -> bool {
        assert!(probe.begin(false, 7));
        probe.step(3, 1, 2);
        probe.vertices(&[Vertex {
            place: [x, 0.0, 0.0, 1.0],
            color: 0xff,
            saturation: 1.0,
            corner_radius: 0.0,
            shader: std::ptr::null(),
        }]);
        probe.end(false)
    }

    #[test]
    fn same_frames() {
        let mut probe = probe();
        assert!(draw(&mut probe, 1.0) && !draw(&mut probe, 1.0));
        assert!(draw(&mut probe, 1.5) && !draw(&mut probe, 1.5));
        // -0 is not 0: it is drawn again, for nothing
        assert!(draw(&mut probe, 0.0) && draw(&mut probe, -0.0));
    }

    #[test]
    fn new_frames() {
        let mut probe = probe();
        assert!(!probe.begin(true, 7) && !probe.begin(false, 8));
        assert!(!FrameProbe::default().begin(false, 0));
        assert!(probe.begin(false, 7) && probe.end(true));
    }
}
