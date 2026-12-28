//! The stars of a game.

use crate::component::{Area, Pair, Place};
use crate::component_state::State;
use crate::geometry::Transform;
use crate::image_layout::{fade, Corner};
use crate::shown::{Library, Shown};
use crate::widget::{is_out, Canvas, Property, Vertex, Widget};
use std::any::Any;
use std::rc::Rc;

pub const STARS: f32 = 5.0;

/// The size of the stars, once the side that is 0 follows the other one. `padding` is left, top, right and bottom.
pub fn size(size: Pair, padding: Area) -> Pair {
    let [left, top, right, bottom] = padding;
    if size[1] == 0.0 {
        [size[0], (size[0] - left - right) / STARS + top + bottom]
    } else if size[0] == 0.0 {
        [(size[1] - top - bottom) * STARS + left + right, size[1]]
    } else {
        size
    }
}

/// The corners of the stars that are filled, then those of the ones behind them.
pub fn corners(size: Pair, padding: Area, value: f32, is_right: bool) -> [Corner; 8] {
    let [mut left, mut top, right, bottom] = padding;
    let end = size[0] - left - right;
    let star = size[1] - top - bottom;
    let mut filled = star * value * STARS;
    let mut all = star * STARS;
    if padding == [0.0; 4] {
        (left, top) = (0.0, 0.0);
    } else {
        filled += left;
        all += left;
    }

    let start = end - all;
    let strips = if is_right {
        [
            (start, start + filled, top, value * STARS),
            (start, end, 0.0, STARS),
        ]
    } else {
        [(left, filled, top, value * STARS), (left, all, top, STARS)]
    };
    let round = |side: f32| (side + 0.5) as i32 as f32;
    let corner = |x: f32, y: f32, texture: Pair| Corner {
        place: [round(x), round(y)],
        texture,
    };
    let mut out = [Corner::default(); 8];
    for (corners, (start, end, top, stars)) in out.chunks_exact_mut(4).zip(strips) {
        corners.copy_from_slice(&[
            corner(start, top, [0.0, 1.0]),
            corner(start, star, [0.0, 0.0]),
            corner(end, top, [stars, 1.0]),
            corner(end, star, [stars, 0.0]),
        ]);
    }
    out
}

/// The pictures of ES, if the theme has none: the stars that are filled, then the other ones.
const PATHS: [&[u8]; 2] = [b":/star_filled.svg", b":/star_unfilled.svg"];

/// The stars that are filled, over the other ones.
pub struct Rating {
    /// From 0 to 1.
    value: f32,
    color: u32,
    unfilled_color: u32,
    is_right: bool,
    library: Rc<dyn Library>,
    textures: [Option<Shown>; 2],
}

impl Rating {
    pub fn new(library: Rc<dyn Library>) -> Self {
        Self {
            value: 0.5,
            color: 0xFFFF_FFFF,
            unfilled_color: 0xFFFF_FFFF,
            is_right: false,
            library,
            textures: [None, None],
        }
    }

    /// `is_filled`: for the stars that are filled, or for the other ones.
    pub fn set_texture(&mut self, is_filled: bool, texture: Shown) {
        self.textures[usize::from(!is_filled)] = Some(texture);
    }

    /// Gives the side that is 0.
    pub fn fit(&self, place: &mut Place) {
        place.size = size(place.size, place.padding);
        let height = place.size[1];
        for texture in self.textures.iter().flatten().filter(|_| height > 0.0) {
            // In whole pixels
            let side = (f64::from(height) + 0.5) as i32 as f32;
            texture.grow((side, side));
        }
    }

    pub fn value(&self) -> f32 {
        self.value
    }

    pub fn set_value(&mut self, value: f32) {
        self.value = value.clamp(0.0, 1.0);
    }

    /// A star more, or none after the last one.
    pub fn press(&mut self) {
        let next = self.value + 1.0 / STARS;
        self.value = if next > 1.0 { 0.0 } else { next };
    }

    /// When the theme does not give a color to the stars that are not filled.
    pub fn use_one_color(&mut self) {
        self.unfilled_color = self.color;
    }
}

impl Widget for Rating {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        if is_out(state, place, canvas) {
            return false;
        }
        canvas.set_matrix(place);
        let Place { size, padding, .. } = state.place;
        canvas.outline(place, [0.0, 0.0, size[0], size[1]], false);

        let corners = corners(size, padding, self.value, self.is_right);
        let opacity = (f64::from(state.seen_opacity()) / 255.0) as f32;
        let (filled, all) = corners.split_at(4);
        for (number, corners, color) in [(1, all, self.unfilled_color), (0, filled, self.color)] {
            // They are only read when they are seen
            let open = || self.library.resource(PATHS[number], true, true);
            if canvas.bind(self.textures[number].get_or_insert_with(open)) {
                let color = fade(color, opacity);
                let vertices = [0, 1, 2, 3].map(|i| Vertex {
                    corner: corners[i],
                    color,
                });
                canvas.strip(&vertices, false);
            }
        }
        true
    }

    fn property(&self, name: &[u8]) -> Option<Property<'_>> {
        (name == b"value").then_some(Property::Number(self.value))
    }

    fn set_property(&mut self, name: &[u8], value: &Property) -> bool {
        match (name, value) {
            (b"value", Property::Number(value)) => self.set_value(*value),
            _ => return false,
        }
        true
    }

    fn set_from_theme(&mut self, name: &[u8], value: &Property) {
        match (name, value) {
            (b"color", Property::Color(color)) => self.color = *color,
            (b"unfilledColor", Property::Color(color)) => self.unfilled_color = *color,
            (b"horizontalAlignment", Property::Text(side)) => self.is_right = **side == *b"right",
            _ => {
                self.set_property(name, value);
            }
        }
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::shown::fake::library;

    #[test]
    fn stars() {
        assert_eq!(size([0.0, 20.0], [1.0, 2.0, 3.0, 4.0]), [74.0, 20.0]);
        assert_eq!(size([54.0, 0.0], [1.0, 2.0, 3.0, 4.0]), [54.0, 16.0]);
        assert_eq!(size([54.0, 7.0], [0.0; 4]), [54.0, 7.0]);

        let left = corners([200.0, 20.0], [0.0; 4], 0.5, false);
        assert_eq!((left[0].place, left[3].place), ([0.0, 0.0], [50.0, 20.0]));
        assert_eq!((left[3].texture, left[7].texture), ([2.5, 0.0], [5.0, 0.0]));
        assert_eq!(left[7].place, [100.0, 20.0]);
        let right = corners([200.0, 20.0], [0.0; 4], 0.5, true);
        assert_eq!(
            (right[0].place, right[3].place),
            ([100.0, 0.0], [150.0, 20.0])
        );
    }

    #[test]
    fn a_star_more() {
        let mut stars = Rating::new(library());
        stars.press();
        assert_eq!(stars.value(), 0.7);
        assert!(stars.set_property(b"value", &Property::Number(1.5)));
        assert_eq!(stars.property(b"value"), Some(Property::Number(1.0)));
        stars.press();
        assert_eq!(stars.value(), 0.0);
        assert!(!stars.set_property(b"color", &Property::Color(1)));
    }
}
