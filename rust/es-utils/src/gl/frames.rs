//! What the components draw. A frame that is the same as the last one is not given to the graphics card
//! (`frame_probe.rs`), and nothing is drawn while there is no window.

use super::api::{Gl, Host, Place};
use super::draw::{round, vertex};
use super::{Blend, Kind, New, Parameters, Renderer, Shader};
use crate::frame_probe::{FrameProbe, Vertex};
use crate::geometry::{Rect, Screen, Transform};
use std::mem;

/// What is drawn or changed, for the fingerprint of the frame.
#[derive(Clone, Copy)]
enum Step {
    Texture = 1,
    Lines,
    Strip,
    Fan,
    Rectangle,
    Projection,
    Matrix,
    Viewport,
    Scissor,
    Stencil,
    NoStencil,
}

/// A part of the screen that can be drawn.
#[derive(Clone, Copy)]
struct Clip {
    /// As it was asked
    asked: Rect,
    /// In the window, and in those that were asked before
    place: Rect,
}

pub struct Frames<G: Gl, H: Host> {
    gl: Option<Renderer<G, H>>,
    probe: FrameProbe,
    /// Something changed that the fingerprint cannot tell
    has_changed: bool,
    clips: Vec<Clip>,
}

impl<G: Gl, H: Host> Default for Frames<G, H> {
    fn default() -> Self {
        Self {
            gl: None,
            probe: FrameProbe::default(),
            has_changed: true,
            clips: Vec::new(),
        }
    }
}

fn in_gl(rect: Rect) -> Place {
    Place {
        x: rect.x,
        y: rect.y,
        width: rect.width,
        height: rect.height,
    }
}

fn pair(first: i32, second: i32) -> u64 {
    (u64::from(first as u32) << 32) | u64::from(second as u32)
}

impl<G: Gl, H: Host> Frames<G, H> {
    /// The window is there.
    pub fn open(&mut self, renderer: Renderer<G, H>) {
        self.gl = Some(renderer);
    }

    /// Before the window is closed.
    pub fn close(&mut self) {
        if let Some(gl) = self.gl.take() {
            gl.close();
        }
    }

    /// The drawing of the window, for what does not change the frame.
    pub fn gl(&mut self) -> Option<&mut Renderer<G, H>> {
        self.gl.as_mut()
    }

    /// Starts to go through a frame without drawing it. Returns whether it is useful: a frame that is already known to
    /// be new is drawn at once. `frame` is the number of the last one.
    pub fn begin(&mut self, has_changed: bool, frame: i32) -> bool {
        let has_changed = mem::take(&mut self.has_changed) || has_changed;
        self.probe.begin(has_changed, frame)
    }

    /// Returns whether the frame has to be drawn.
    pub fn end(&mut self, has_changed: bool) -> bool {
        // A new picture of a video can come while the frame is gone through
        let has_changed = mem::take(&mut self.has_changed) || has_changed;
        self.probe.end(has_changed)
    }

    pub fn is_probing(&self) -> bool {
        self.probe.is_probing()
    }

    /// The window shows this frame.
    pub fn show(&mut self, frame: i32) {
        self.probe.show(frame);
    }

    /// `step` is in the fingerprint of the frame that is gone through.
    fn note(&mut self, step: Step, first: u64, second: u64) {
        if self.probe.is_probing() {
            self.probe.step(step as u32, first, second);
        }
    }

    fn note_numbers(&mut self, numbers: &[f32]) {
        if self.probe.is_probing() {
            self.probe.numbers(numbers);
        }
    }

    fn note_vertices(&mut self, step: Step, blend: Option<Blend>, vertices: &[Vertex]) {
        let [from, to] = blend.map_or([0, 0], |blend| [blend.source, blend.destination]);
        self.note(step, from.into(), to.into());
        if self.probe.is_probing() {
            self.probe.vertices(vertices);
        }
    }

    fn note_place(&mut self, step: Step, place: Rect) {
        let (corner, size) = (pair(place.x, place.y), pair(place.width, place.height));
        self.note(step, corner, size);
    }

    /// What really draws: none while the frame is only gone through.
    fn card(&mut self) -> Option<&mut Renderer<G, H>> {
        let is_probing = self.probe.is_probing();
        self.gl.as_mut().filter(|_| !is_probing)
    }

    /// Returns 0 if the texture cannot be made.
    pub fn create_texture(&mut self, new: New, pixels: Option<&[u8]>) -> u32 {
        self.has_changed = true;
        let gl = self.gl.as_mut();
        gl.map_or(0, |gl| gl.create_texture(new, pixels))
    }

    pub fn destroy_texture(&mut self, texture: u32) {
        self.has_changed = true;
        if let Some(gl) = &mut self.gl {
            gl.destroy_texture(texture);
        }
    }

    pub fn update_texture(
        &mut self,
        texture: u32,
        kind: Kind,
        place: [u32; 4],
        pixels: Option<&[u8]>,
    ) {
        self.has_changed = true;
        if let Some(gl) = &mut self.gl {
            gl.update_texture(texture, kind, place, pixels);
        }
    }

    pub fn bind(&mut self, texture: u32) {
        self.note(Step::Texture, texture.into(), 0);
        if let Some(gl) = self.card() {
            gl.bind(texture);
        }
    }

    /// The screen has another size, or another place in the window.
    pub fn fit(&mut self, screen: &Screen) {
        self.set_viewport(screen.viewport());
        self.set_projection(&screen.projection());
    }

    /// Only the margins of the screen changed.
    pub fn fit_margins(&mut self, screen: &Screen) {
        self.set_viewport(screen.viewport_with_margins());
    }

    fn set_projection(&mut self, projection: &Transform) {
        self.note(Step::Projection, 0, 0);
        self.note_numbers(&projection.0);
        if let Some(gl) = self.card() {
            gl.set_projection(projection);
        }
    }

    pub fn set_matrix(&mut self, matrix: &Transform) {
        self.note(Step::Matrix, 0, 0);
        self.note_numbers(&matrix.0);
        if let Some(gl) = self.card() {
            gl.set_matrix(matrix);
        }
    }

    fn set_viewport(&mut self, place: Rect) {
        self.note_place(Step::Viewport, place);
        if let Some(gl) = self.card() {
            gl.set_viewport(in_gl(place));
        }
    }

    /// An empty place is the whole window.
    fn set_scissor(&mut self, place: Rect) {
        self.note_place(Step::Scissor, place);
        if let Some(gl) = self.card() {
            gl.set_scissor(in_gl(place));
        }
    }

    /// Only this part of the screen is drawn from now on, in the one that already was. A width or a height of 0 goes to
    /// the end of the screen.
    pub fn push_clip(&mut self, asked: Rect, screen: &Screen) {
        let parent = self.clips.last().map(|clip| clip.place);
        let place = screen.clip(asked, parent);
        self.clips.push(Clip { asked, place });
        self.set_scissor(screen.leave_margins(place));
    }

    /// The part of the screen that was drawn before `push_clip`. Returns false if there was none.
    pub fn pop_clip(&mut self, screen: &Screen) -> bool {
        if self.clips.pop().is_none() {
            return false;
        }
        let last = self.clips.last();
        self.set_scissor(last.map_or(Rect::default(), |clip| screen.leave_margins(clip.place)));
        true
    }

    /// Whether a part of this place can be drawn.
    pub fn is_visible(&self, place: [f32; 4], screen: &Screen) -> bool {
        screen.shows(place, self.clips.last().map(|clip| clip.asked))
    }

    pub fn draw_lines(&mut self, vertices: &[Vertex], blend: Blend) {
        self.note_vertices(Step::Lines, Some(blend), vertices);
        if let Some(gl) = self.card() {
            gl.draw_lines(vertices, blend);
        }
    }

    pub fn draw_strip(
        &mut self,
        vertices: &[Vertex],
        blend: Blend,
        has_changed: bool,
        shader: Option<&Shader>,
    ) {
        self.note_vertices(Step::Strip, Some(blend), vertices);
        // A shader can move by itself: it knows the number of the frame
        if shader.is_some() {
            self.probe.ask_for_new();
        }
        if let Some(gl) = self.card() {
            gl.draw_strip(vertices, blend, has_changed, shader);
        }
    }

    pub fn draw_fan(&mut self, vertices: &[Vertex], blend: Blend) {
        self.note_vertices(Step::Fan, Some(blend), vertices);
        if let Some(gl) = self.card() {
            gl.draw_fan(vertices, blend);
        }
    }

    /// `colors`: of the inside, then of the border.
    pub fn draw_rectangle(&mut self, place: [f32; 4], colors: [u32; 2], border: f32, radius: f32) {
        let [x, y, width, height] = place;
        self.note(Step::Rectangle, colors[0].into(), colors[1].into());
        self.note_numbers(&[x, y, width, height, border, radius]);
        if let Some(gl) = self.card() {
            gl.draw_rectangle(place, colors, border, radius);
        }
    }

    /// A rectangle whose color goes from the first one to the second one, from the top or from the left.
    pub fn draw_plain(&mut self, place: [f32; 4], colors: [u32; 2], from_top: bool, blend: Blend) {
        let [x, y, width, height] = place;
        let (right, bottom) = (x + width, y + height);
        let [first, last] = colors.map(u32::swap_bytes);
        let (below, beside) = if from_top {
            (last, first)
        } else {
            (first, last)
        };
        let vertices = [
            vertex(x, y, first),
            vertex(x, bottom, below),
            vertex(right, y, beside),
            vertex(right, bottom, last),
        ];
        self.bind(0);
        self.draw_strip(&vertices, blend, true, None);
    }

    pub fn draw_round(&mut self, place: [f32; 4], radius: f32, color: u32, blend: Blend) {
        self.bind(0);
        self.draw_fan(&round(place, radius, color), blend);
    }

    fn set_stencil(&mut self, vertices: &[Vertex]) {
        self.note_vertices(Step::Stencil, None, vertices);
        if let Some(gl) = self.card() {
            gl.set_stencil(vertices);
        }
    }

    /// What is drawn next is cut by a rectangle with round corners.
    pub fn cut_round(&mut self, place: [f32; 4], radius: f32) {
        self.set_stencil(&round(place, radius, u32::MAX));
    }

    pub fn disable_stencil(&mut self) {
        self.note(Step::NoStencil, 0, 0);
        if let Some(gl) = self.card() {
            gl.disable_stencil();
        }
    }

    /// Changes a part of the screen. With `is_kept`, returns a new texture with the result instead, or 0.
    pub fn apply_effect(
        &mut self,
        path: &[u8],
        place: [f32; 4],
        parameters: &Parameters,
        is_kept: bool,
    ) -> u32 {
        self.probe.ask_for_new();
        let gl = self.card();
        gl.map_or(0, |gl| gl.apply_effect(path, place, parameters, is_kept))
    }
}
