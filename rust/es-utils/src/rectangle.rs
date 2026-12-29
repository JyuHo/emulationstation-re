//! A rectangle of a theme, with a border, round corners, shadows or a second color.

use crate::component_state::State;
use crate::expression::fixed;
use crate::geometry::Transform;
use crate::image_layout::Corner;
use crate::shown::{Library, Shown};
use crate::widget::{is_out, Canvas, Property, Vertex, Widget};
use std::any::Any;
use std::rc::Rc;

pub struct Rectangle {
    color: u32,
    /// The color at the other end, if there is one.
    end: u32,
    has_gradient: bool,
    is_horizontal: bool,
    corners: f32,
    border: Line,
    inner_shadow: Line,
    outer_shadow: Line,
    library: Rc<dyn Library>,
    /// What its shader draws on, once it is needed
    white: Option<Shown>,
}

/// Below 1, the size is a part of the height.
struct Line {
    size: f32,
    color: u32,
}

impl Line {
    fn pixels(&self, height: f32) -> f32 {
        if self.size < 1.0 {
            height * self.size
        } else {
            self.size
        }
    }
}

fn is_seen(color: u32) -> bool {
    color & 0xFF != 0
}

impl Rectangle {
    pub fn new(library: Rc<dyn Library>) -> Self {
        let line = |size| Line { size, color: 0 };
        Self {
            color: 0,
            end: 0,
            has_gradient: false,
            is_horizontal: false,
            corners: 0.0,
            border: line(1.0),
            inner_shadow: line(0.0),
            outer_shadow: line(0.0),
            library,
            white: None,
        }
    }

    fn has_border(&self) -> bool {
        self.border.size > 0.0 && is_seen(self.border.color)
    }

    /// The renderer can do without the shader for the simplest ones.
    fn needs_shader(&self) -> bool {
        self.corners != 0.0
            || self.inner_shadow.size > 0.0
            || self.outer_shadow.size > 0.0
            || self.has_gradient
            || self.has_border()
    }

    /// The border and the shadow are around the rectangle.
    fn vertices(&self, [width, height]: [f32; 2]) -> [Vertex; 4] {
        let border = if self.border.size > 0.0 {
            self.border.pixels(height)
        } else {
            0.0
        };
        let around = (self.outer_shadow.pixels(height) + border).max(0.0);
        let end = if self.has_gradient {
            self.end
        } else {
            self.color
        };
        std::array::from_fn(|i| {
            let (is_right, is_low) = (i >= 2, i % 2 == 1);
            let at = |is_far, length: f32| if is_far { length + around } else { -around };
            let is_end = [is_low, is_right][usize::from(self.is_horizontal)];
            Vertex {
                corner: Corner {
                    place: [at(is_right, width), at(is_low, height)],
                    texture: [is_right, is_low].map(|is_far| f32::from(u8::from(is_far))),
                },
                color: if is_end { end } else { self.color },
            }
        })
    }

    fn draw_plain(
        &self,
        state: &State,
        place: &Transform,
        canvas: &mut dyn Canvas,
        colors: [u32; 2],
    ) {
        let margin = if self.corners == 0.0 {
            0.0
        } else {
            (self.border.size + 1.0) / 2.0
        };
        let [width, height] = state.place.size.map(|side| side - 2.0 * margin);
        canvas.set_matrix(place);
        let area = [margin, margin, width, height];
        canvas.bordered_rect(area, colors, self.border.size, self.corners);
    }
}

impl Widget for Rectangle {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        if is_out(state, place, canvas) {
            return false;
        }
        canvas.set_matrix(place);
        if !is_seen(self.color) && !self.has_border() {
            return true;
        }
        if self.needs_shader() {
            let library = &self.library;
            let open = || library.resource(b":/white.png", false, false);
            if canvas.bind(self.white.get_or_insert_with(open)) {
                canvas.strip(&self.vertices(state.place.size), true);
            }
        } else if self.color != 0 {
            self.draw_plain(state, place, canvas, [self.color, 0]);
        }
        true
    }

    fn render_over(&mut self, state: &State, place: &Transform, canvas: &mut dyn Canvas) {
        let is_drawn = is_seen(self.color) || self.has_border();
        let is_plain = is_drawn && !self.needs_shader();
        if is_plain && self.border.size != 0.0 && self.border.color != 0 {
            self.draw_plain(state, place, canvas, [0, self.border.color]);
        }
    }

    fn property(&self, name: &[u8]) -> Option<Property<'_>> {
        Some(match name {
            b"color" => Property::Color(self.color),
            b"colorEnd" => Property::Color(self.end),
            b"borderColor" => Property::Color(self.border.color),
            b"innerShadowColor" => Property::Color(self.inner_shadow.color),
            b"outerShadowColor" => Property::Color(self.outer_shadow.color),
            b"borderSize" => Property::Number(self.border.size),
            b"roundCorners" => Property::Number(self.corners),
            b"innerShadowSize" => Property::Number(self.inner_shadow.size),
            b"outerShadowSize" => Property::Number(self.outer_shadow.size),
            _ => return None,
        })
    }

    fn set_property(&mut self, name: &[u8], value: &Property) -> bool {
        match (name, value) {
            (b"color", Property::Color(color)) => self.color = *color,
            (b"colorEnd", Property::Color(color)) => self.end = *color,
            (b"borderColor", Property::Color(color)) => self.border.color = *color,
            (b"innerShadowColor", Property::Color(color)) => self.inner_shadow.color = *color,
            (b"outerShadowColor", Property::Color(color)) => self.outer_shadow.color = *color,
            (b"borderSize", Property::Number(size)) => self.border.size = *size,
            (b"roundCorners", Property::Number(size)) => self.corners = *size,
            (b"innerShadowSize", Property::Number(size)) => self.inner_shadow.size = *size,
            (b"outerShadowSize", Property::Number(size)) => self.outer_shadow.size = *size,
            (b"gradientType", Property::Text(kind)) => {
                self.has_gradient = true;
                self.is_horizontal = **kind == *b"horizontal";
            }
            _ => return false,
        }
        true
    }

    /// The second color is enough to have a gradient, but an animation that changes it does not make one.
    fn set_from_theme(&mut self, name: &[u8], value: &Property) {
        self.has_gradient |= name == b"colorEnd";
        self.set_property(name, value);
    }

    fn shader_parameters(&self) -> Vec<(&'static str, String)> {
        let number = |value: f32| fixed(f64::from(value));
        let color = |value: u32| format!("{value:08X}");
        vec![
            ("borderSize", number(self.border.size)),
            ("borderColor", color(self.border.color)),
            ("cornerRadius", number(self.corners)),
            ("innerShadowSize", number(self.inner_shadow.size)),
            ("innerShadowColor", color(self.inner_shadow.color)),
            ("outerShadowSize", number(self.outer_shadow.size)),
            ("outerShadowColor", color(self.outer_shadow.color)),
            ("bilinearFiltering", "false".into()),
        ]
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
    fn a_gradient() {
        let mut rectangle = Rectangle::new(library());
        rectangle.set_property(b"color", &Property::Color(1));
        rectangle.set_property(b"colorEnd", &Property::Color(2));
        let colors = |rectangle: &Rectangle| rectangle.vertices([10.0, 20.0]).map(|v| v.color);
        assert_eq!(colors(&rectangle), [1; 4], "an animation does not make one");
        rectangle.set_from_theme(b"colorEnd", &Property::Color(2));
        assert_eq!(colors(&rectangle), [1, 2, 1, 2]);
        rectangle.set_property(b"gradientType", &Property::Text(b"horizontal"[..].into()));
        assert_eq!(colors(&rectangle), [1, 1, 2, 2]);
    }

    #[test]
    fn a_property_needs_its_kind() {
        let mut rectangle = Rectangle::new(library());
        assert!(!rectangle.set_property(b"borderSize", &Property::Color(3)));
        assert!(!rectangle.set_property(b"pos", &Property::Number(3.0)));
        assert!(rectangle.set_property(b"borderSize", &Property::Number(3.0)));
        assert_eq!(
            rectangle.property(b"borderSize"),
            Some(Property::Number(3.0))
        );
    }
}
