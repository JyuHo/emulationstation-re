//! A component of the interface that is written in Rust only. What all the components have is in its [`State`].

use crate::component::{Area, Pair};
use crate::component_state::State;
use crate::geometry::Transform;
use std::any::Any;

pub trait Widget: Any {
    /// `elapsed`: the milliseconds since the last time.
    fn update(&mut self, state: &mut State, elapsed: i32);

    /// Only called when it is visible. `place` is where its corner is on the screen.
    fn render(&self, state: &State, place: &Transform, canvas: &mut dyn Canvas);

    /// To find its own type again.
    fn as_any(&mut self) -> &mut dyn Any;
}

/// What a widget draws on. The colors are written 0xRRGGBBAA, and the areas start from the last matrix.
pub trait Canvas {
    /// The width and the height, in pixels.
    fn screen(&self) -> Pair;
    /// Whether a part of what is at this place is on the screen, and not cut.
    fn shows(&self, place: &Transform, size: Pair) -> bool;
    fn set_matrix(&mut self, matrix: &Transform);
    fn rect(&mut self, area: Area, color: u32);
    fn round_rect(&mut self, area: Area, radius: f32, color: u32);
}
