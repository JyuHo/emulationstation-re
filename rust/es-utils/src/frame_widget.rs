//! The frame of a window or a button, drawn with the nine parts of a picture (see [`frame`](crate::frame)).

use crate::animation::mix_colors;
use crate::component::{Area, Pair};
use crate::component_state::State;
use crate::frame::{nine_parts, pulse};
use crate::geometry::Transform;
use crate::image_layout::fade;
use crate::shown::{Held, Shown};
use crate::widget::{is_out, Canvas, Property, Vertex, Widget};
use std::any::Any;

pub struct Frame {
    pub edge: u32,
    pub center: u32,
    /// The size of a corner in pixels. Up to 1, the picture of ES is not used, and it is a part of the frame.
    pub corner: Pair,
    /// Whether the picture is the one of ES, not of a theme.
    pub has_default_picture: bool,
    pub held: Held,
    /// The size of the picture. The one of the last picture stays until the next one is loaded.
    texture: Option<Pair>,
    /// The color it goes to, in `duration` milliseconds, then comes back from. It stays the same if this is 0.
    pub other: u32,
    pub duration: f32,
    time: f32,
}

impl Frame {
    pub fn new(edge: u32, center: u32) -> Self {
        Self {
            edge,
            center,
            corner: [16.0; 2],
            has_default_picture: false,
            held: Held::default(),
            texture: None,
            other: 0xFFFF_FFFF,
            duration: 0.0,
            time: 0.0,
        }
    }

    fn read_size(&mut self) {
        let size = self.held.texture().map(|texture| texture.sizes().0);
        let size = size.filter(|&(width, height)| width > 0 && height > 0);
        self.texture = size.map(|(width, height)| [width as f32, height as f32]);
    }

    /// False if it is not loaded yet.
    pub fn set_picture(&mut self, state: &State, texture: Shown, is_default: bool) -> bool {
        self.has_default_picture = is_default;
        self.held.replace(state, Some(texture));
        // Not asked again to the texture: a thread can load it meanwhile, and `arrive` would never say it
        let is_known = self.held.is_known();
        if is_known {
            self.read_size();
        }
        is_known
    }

    /// To call at each frame. True once its picture is loaded.
    pub fn arrive(&mut self, state: &State) -> bool {
        let has_arrived = self.held.arrive(state);
        if has_arrived {
            self.read_size();
        }
        has_arrived
    }

    /// False if its picture is empty.
    pub fn has_size(&self) -> bool {
        self.texture.is_some()
    }

    pub fn is_animated(&self) -> bool {
        self.duration > 0.0
    }

    /// The place and the size of a frame around something at `position`, with `more` pixels in all.
    pub fn around(&self, size: Pair, position: Pair, more: Pair, origin: Pair) -> Area {
        let corner = self.corner;
        let place = |i: usize| {
            let start = position[i] - more[i] / 2.0;
            start + (-corner[i] + (corner[i] + corner[i]) * origin[i].clamp(0.0, 1.0))
        };
        let length = |i: usize| size[i] + more[i] + corner[i] * 2.0;
        [place(0), place(1), length(0), length(1)]
    }

    fn shown(&self, color: u32, state: &State) -> u32 {
        let color = if self.is_animated() {
            mix_colors(color, self.other, pulse(self.time, self.duration))
        } else {
            color
        };
        fade(color, f32::from(state.seen_opacity()) / 255.0)
    }

    /// The first and the last corners of each part are there twice, so that all is drawn as a single strip.
    fn vertices(&self, state: &State, texture: Pair) -> Vec<Vertex> {
        let parts = nine_parts(state.place.size, self.corner, state.place.padding, texture);
        let (edge, center) = (self.shown(self.edge, state), self.shown(self.center, state));
        let corners = parts.iter().enumerate().flat_map(|(part, corners)| {
            let color = if part == 4 { center } else { edge };
            [0, 0, 1, 2, 3, 3].map(|i| Vertex {
                corner: corners[i],
                color,
            })
        });
        corners.collect()
    }
}

impl Widget for Frame {
    fn update(&mut self, _state: &mut State, elapsed: i32) {
        if self.is_animated() {
            self.time += elapsed as f32;
            if self.time >= 2.0 * self.duration {
                self.time = 0.0;
            }
        }
    }

    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        let Some(texture) = self.texture else {
            self.held.bind(canvas); // it is loaded for the next times
            return false;
        };
        if is_out(state, place, canvas) {
            return false;
        }
        canvas.change_behind(place, state.place.size);

        let [width, height] = state.place.size;
        let [corner, other_corner] = self.corner;
        if self.has_default_picture && corner <= 1.0 && corner == other_corner {
            let area = [0.0, 0.0, width, height];
            let color = self.shown(self.edge, state);
            canvas.set_matrix(place);
            if corner > 0.0 {
                let radius = (width.max(height) * corner) as i32;
                canvas.round_rect(area, radius as f32, color);
            } else {
                canvas.rect(area, color);
            }
        } else if self.held.bind(canvas) {
            canvas.set_matrix(place);
            canvas.strip(&self.vertices(state, texture), false);
        }
        true
    }

    fn property(&self, name: &[u8]) -> Option<Property<'_>> {
        Some(match name {
            b"color" | b"centerColor" => Property::Color(self.center),
            b"edgeColor" => Property::Color(self.edge),
            b"animateColor" => Property::Color(self.other),
            b"cornerSize" => Property::Pair(self.corner),
            _ => return None,
        })
    }

    fn set_property(&mut self, name: &[u8], value: &Property) -> bool {
        match (name, value) {
            (b"color", Property::Color(color)) => (self.center, self.edge) = (*color, *color),
            (b"centerColor", Property::Color(color)) => self.center = *color,
            (b"edgeColor", Property::Color(color)) => self.edge = *color,
            (b"animateColor", Property::Color(color)) => self.other = *color,
            (b"cornerSize", Property::Pair(size)) => self.corner = *size,
            _ => return false,
        }
        true
    }

    fn set_from_theme(&mut self, name: &[u8], value: &Property) {
        if let (b"animateColorTime", Property::Number(duration)) = (name, value) {
            self.duration = *duration;
        }
        self.set_property(name, value);
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::shown::fake::Fake;

    #[test]
    fn around_a_text() {
        let frame = Frame::new(0, 0);
        let area = frame.around([100.0, 20.0], [10.0, 10.0], [4.0, 0.0], [0.0; 2]);
        assert_eq!(area, [-8.0, -6.0, 136.0, 52.0]);
        // The origin at the other corner
        let area = frame.around([100.0, 20.0], [110.0, 30.0], [0.0; 2], [1.0; 2]);
        assert_eq!(area, [126.0, 46.0, 132.0, 52.0]);
    }

    #[test]
    fn changes_its_color() {
        let mut frame = Frame::new(0xFF, 0xFFFF_FFFF);
        let mut state = State::default();
        frame.other = 0xFF;
        frame.duration = 100.0;
        assert_eq!(frame.shown(frame.center, &state), 0xFF);
        frame.update(&mut state, 100);
        assert_eq!(frame.shown(frame.center, &state), 0xFFFF_FFFF);
        frame.update(&mut state, 100);
        assert_eq!(frame.time, 0.0);
    }

    #[test]
    fn loaded_by_a_thread_at_the_same_time() {
        let mut frame = Frame::new(0, 0);
        let state = State::default();
        let picture = Fake::new(false);
        picture.seen().is_late = true;
        assert!(!frame.set_picture(&state, picture, false) && !frame.has_size());
        assert!(frame.arrive(&state) && frame.has_size());
    }
}
