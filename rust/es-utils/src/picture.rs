//! A picture on the screen: its place and its corners (see [`image_layout`](crate::image_layout)), its colors, how it
//! appears once it is loaded, and its reflection.

use crate::component::Pair;
use crate::component_state::State;
use crate::geometry::Transform;
use crate::image_layout::{fade, picture_opacity, radius, reflection, Corner, Image};
use crate::pictures::Limit;
use crate::shown::{grow, Held};
use crate::widget::{is_out, Canvas, Look, Property, RoundArea, Vertex, Widget};
use std::any::Any;

/// What is asked for the picture. C++ also reads and changes it.
#[derive(Clone, Debug)]
#[repr(C)]
pub struct Options {
    /// The size that was asked. 0 for a side that follows the other one.
    pub target: Pair,
    /// How far the reflection is seen, at its top and at its bottom.
    pub reflection: Pair,
    pub color: u32,
    pub color_end: u32,
    /// Below 1, it is a part of the longest side.
    pub round_corners: f32,
    pub saturation: f32,
    /// Where it is in the target: -1 for the start, 0 for the middle and 1 for the end.
    pub horizontal: i8,
    pub vertical: i8,
    /// Whole inside the target.
    pub is_max: bool,
    /// Covers the target, and is cut.
    pub is_min: bool,
    pub flips_x: bool,
    pub flips_y: bool,
    pub is_color_horizontal: bool,
    /// Whether the reflection starts at the end of the target, not of the picture.
    pub reflects_on_frame: bool,
    /// Whether it appears little by little once it is loaded.
    pub fades: bool,
    /// It is always loaded before it is drawn.
    pub is_loaded_first: bool,
    pub has_shader: bool,
    /// Even if it is out of the screen.
    pub is_always_drawn: bool,
}

pub struct Picture {
    pub options: Options,
    pub held: Held,
    crop_start: Pair,
    crop_end: Pair,
    corners: [Corner; 4],
    colors: [u32; 4],
    /// What is seen when the corners are round.
    cut: Option<RoundArea>,
    /// How far it has appeared, out of 255. None once it is there.
    appeared: Option<u8>,
    is_clipping: bool,
}

/// What is added to the opacity for each image of the screen.
const APPEARANCE_STEP: u8 = 255 / 10;

impl Picture {
    pub fn new(is_loaded_first: bool) -> Self {
        Self {
            options: Options {
                target: [0.0; 2],
                reflection: [0.0; 2],
                color: 0xFFFF_FFFF,
                color_end: 0xFFFF_FFFF,
                round_corners: 0.0,
                saturation: 1.0,
                horizontal: 0,
                vertical: 0,
                is_max: false,
                is_min: false,
                flips_x: false,
                flips_y: false,
                is_color_horizontal: true,
                reflects_on_frame: false,
                fades: true,
                is_loaded_first,
                has_shader: true,
                is_always_drawn: false,
            },
            held: Held::default(),
            crop_start: [0.0; 2],
            crop_end: [1.0; 2],
            corners: [Corner::default(); 4],
            colors: [0xFFFF_FFFF; 4],
            cut: None,
            appeared: None,
            is_clipping: false,
        }
    }

    fn image(&self, state: &State) -> Image {
        let options = &self.options;
        Image {
            size: state.place.size,
            target: options.target,
            padding: state.place.padding,
            origin: state.place.origin,
            crop_start: self.crop_start,
            crop_end: self.crop_end,
            is_max: options.is_max,
            is_min: options.is_min,
            is_tiled: false,
            is_drawing: false,
            flips_x: options.flips_x,
            flips_y: options.flips_y,
            starts_at_top: false,
        }
    }

    /// Finds its size for its texture. False if it does not know it yet.
    pub fn resize(&mut self, state: &mut State) -> bool {
        let Some(texture) = self.held.texture() else {
            return false;
        };
        let (pixels, (width, height)) = texture.sizes();
        if pixels == (0, 0) || (width, height) == (0.0, 0.0) {
            return false;
        }
        let mut image = self.image(state);
        image.is_tiled = texture.is_repeated();
        image.resize([width, height]);
        state.place.size = image.size;
        grow(texture, image.size);
        self.crop_start = image.crop_start;
        self.crop_end = image.crop_end;
        true
    }

    /// The size for the other components.
    pub fn shown_size(&self, state: &State) -> Pair {
        self.image(state).shown_size()
    }

    pub fn loaded_size(&self, state: &State, screen: Pair) -> Option<Limit> {
        self.image(state).loaded_size(screen)
    }

    /// False if its texture is not loaded yet.
    pub fn update_corners(&mut self, state: &State) -> bool {
        let Some(texture) = self.held.texture() else {
            return false;
        };
        let (width, height) = texture.sizes().0;
        if (width, height) == (0, 0) {
            return false;
        }
        let image = Image {
            is_tiled: texture.is_repeated(),
            is_drawing: texture.is_drawing(),
            ..self.image(state)
        };
        self.corners = image.corners([width as f32, height as f32]);
        true
    }

    fn opacity(&self, state: &State) -> f32 {
        picture_opacity(state.seen_opacity(), self.appeared.unwrap_or(255))
    }

    pub fn update_colors(&mut self, state: &State) {
        let options = &self.options;
        let opacity = self.opacity(state);
        let [start, end] = [options.color, options.color_end].map(|color| fade(color, opacity));
        self.colors = if options.is_color_horizontal {
            [start, end, start, end]
        } else {
            [start, start, end, end]
        };
    }

    /// `is_in_shader`: the shader makes the corners round.
    pub fn update_cut(&mut self, state: &State, is_in_shader: bool) {
        let asked = self.options.round_corners;
        self.cut = (asked > 0.0 && !is_in_shader).then(|| {
            let area = self.image(state).rounded();
            RoundArea {
                area,
                radius: radius(asked, [area[2], area[3]]),
            }
        });
    }

    /// Hides it until it is loaded, then shows it little by little.
    fn appear(&mut self, state: &State, is_loaded: bool) {
        if !self.options.fades || self.options.is_loaded_first {
            return;
        }
        self.appeared = match (self.appeared, is_loaded) {
            (None, false) => Some(0),
            (Some(seen), true) => seen.checked_add(APPEARANCE_STEP),
            _ => return,
        };
        self.update_colors(state);
    }

    /// The four corners of the reflection, that is upside down.
    fn reflection(&self, state: &State) -> [Vertex; 4] {
        let options = &self.options;
        let colors = reflection(options.color, self.opacity(state), options.reflection);
        let height = if options.reflects_on_frame {
            options.target[1]
        } else {
            self.corners[1].place[1] - self.corners[0].place[1]
        };
        let height = height as i32 as f32;
        std::array::from_fn(|i| {
            let Corner { place, texture } = self.corners[i];
            // The other end of the same side
            let opposite = self.corners[i ^ 1].texture;
            Vertex {
                corner: Corner {
                    place: [place[0], place[1] + height],
                    texture: [texture[0], opposite[1]],
                },
                color: colors[i % 2],
            }
        })
    }

    fn draw(&self, state: &State, canvas: &mut dyn Canvas) {
        let options = &self.options;
        let vertices = std::array::from_fn(|i| Vertex {
            corner: self.corners[i],
            color: self.colors[i],
        });
        let radius = radius(options.round_corners, state.place.size);
        let look = Look {
            saturation: options.saturation,
            radius: if self.cut.is_some() { 0.0 } else { radius },
            cut: self.cut.unwrap_or_default(),
            is_cut: self.cut.is_some(),
            has_shader: options.has_shader,
        };
        canvas.picture(&vertices, &look);
        if options.reflection != [0.0; 2] {
            canvas.strip(&self.reflection(state), false);
        }
    }
}

impl Widget for Picture {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        if self.held.is_unread(canvas) {
            return false;
        }
        if !self.options.is_always_drawn && is_out(state, place, canvas) {
            return false;
        }
        if self.options.color == 0 {
            return true;
        }

        let [width, height] = state.place.size;
        canvas.outline(place, [0.0, 0.0, width, height], false);
        if self.held.texture().is_none() || state.seen_opacity() == 0 {
            return true;
        }
        let (target, origin) = (self.options.target, state.place.origin);
        let start = |i: usize| -((target[i] - state.place.size[i]) * origin[i]);
        canvas.outline(place, [start(0), start(1), target[0], target[1]], true);

        if !self.held.bind(canvas) {
            self.appear(state, false);
            return false;
        }
        canvas.clip(true);
        self.is_clipping = true;
        let sides = [self.options.horizontal, self.options.vertical];
        for [x, y] in self.image(state).alignment(sides) {
            place.translate([x, y, 0.0]);
        }
        canvas.set_matrix(place);
        self.appear(state, true);
        self.draw(state, canvas);
        true
    }

    fn render_over(&mut self, _state: &State, _place: &Transform, canvas: &mut dyn Canvas) {
        if std::mem::take(&mut self.is_clipping) {
            canvas.clip(false);
        }
    }

    fn property(&self, name: &[u8]) -> Option<Property<'_>> {
        let options = &self.options;
        Some(match name {
            b"color" => Property::Color(options.color),
            b"colorEnd" => Property::Color(options.color_end),
            b"reflexion" => Property::Pair(options.reflection),
            b"roundCorners" => Property::Number(options.round_corners),
            b"saturation" => Property::Number(options.saturation),
            b"autoFade" => Property::Bool(options.fades),
            b"shader.enabled" => Property::Bool(options.has_shader),
            _ => return None,
        })
    }

    fn set_property(&mut self, name: &[u8], value: &Property) -> bool {
        let options = &mut self.options;
        match (name, value) {
            (b"color", Property::Color(color)) => {
                if options.color == options.color_end {
                    options.color_end = *color;
                }
                options.color = *color;
            }
            (b"colorEnd", Property::Color(color)) => options.color_end = *color,
            (b"reflexion", Property::Pair(parts)) => options.reflection = *parts,
            (b"roundCorners", Property::Number(radius)) => options.round_corners = *radius,
            (b"saturation", Property::Number(saturation)) => options.saturation = *saturation,
            (b"autoFade", Property::Bool(fades)) => options.fades = *fades,
            (b"shader.enabled", Property::Bool(is_on)) => options.has_shader = *is_on,
            _ => return false,
        }
        true
    }

    fn set_from_theme(&mut self, name: &[u8], value: &Property) {
        let options = &mut self.options;
        // The side of the start, the one of the end, or the middle
        let side =
            |text: &[u8], start: &[u8], end: &[u8]| i8::from(text == end) - i8::from(text == start);
        match (name, value) {
            (b"color", Property::Color(color)) => {
                (options.color, options.color_end) = (*color, *color);
            }
            // The names are the other way round, and the themes are made with it
            (b"gradientType", Property::Text(kind)) => {
                options.is_color_horizontal = kind[..] != b"horizontal"[..];
            }
            (b"reflexionOnFrame", Property::Bool(is_on)) => options.reflects_on_frame = *is_on,
            (b"horizontalAlignment", Property::Text(text)) => {
                options.horizontal = side(text, b"left", b"right");
            }
            (b"verticalAlignment", Property::Text(text)) => {
                options.vertical = side(text, b"top", b"bottom");
            }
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

    #[test]
    fn appears_once_loaded() {
        let state = State::default();
        let mut picture = Picture::new(false);
        picture.appear(&state, true);
        assert_eq!(picture.appeared, None);
        picture.appear(&state, false);
        assert_eq!(picture.colors, [0xFFFF_FF00; 4]);
        for _ in 0..10 {
            picture.appear(&state, true);
        }
        assert_eq!(picture.appeared, Some(250));
        picture.appear(&state, true);
        assert_eq!((picture.appeared, picture.colors), (None, [0xFFFF_FFFF; 4]));
    }

    #[test]
    fn colors_of_a_theme() {
        let mut picture = Picture::new(false);
        let text = |text: &'static [u8]| Property::Text(text.into());
        picture.set_from_theme(b"color", &Property::Color(0xFF));
        picture.set_from_theme(b"colorEnd", &Property::Color(0x1122_33FF));
        picture.set_from_theme(b"gradientType", &text(b"horizontal"));
        picture.set_from_theme(b"verticalAlignment", &text(b"bottom"));
        picture.set_from_theme(b"horizontalAlignment", &text(b"left"));
        picture.update_colors(&State::default());
        assert_eq!(picture.colors, [0xFF, 0xFF, 0x1122_33FF, 0x1122_33FF]);
        let options = &picture.options;
        assert_eq!((options.horizontal, options.vertical), (-1, 1));
    }
}
