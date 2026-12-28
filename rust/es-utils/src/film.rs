//! The picture of a video on the screen: its place and its corners (see [`image_layout`](crate::image_layout)), and how
//! it appears (see [`video`](crate::video)).

use crate::component::Pair;
use crate::component_state::State;
use crate::geometry::Transform;
use crate::image_layout::{fade, radius, video_opacity, Corner, Image};
use crate::shown::Shown;
use crate::video::{effect_scale, Effect, Playback};
use crate::widget::{Canvas, Look, Property, RoundArea, Vertex, Widget};
use std::any::Any;

/// What is asked for the video, and where it is. C++ also reads and changes it.
#[derive(Clone)]
#[repr(C)]
pub struct Options {
    pub playback: Playback,
    /// The size that was asked. 0 for a side that follows the other one.
    pub target: Pair,
    pub color: u32,
    /// Below 1, it is a part of the longest side.
    pub round_corners: f32,
    pub saturation: f32,
    pub effect: Effect,
    /// Whole inside the target.
    pub is_max: bool,
    /// Covers the target, and is cut.
    pub is_min: bool,
    /// Whether the effect is played when it appears.
    pub has_effect: bool,
    /// Whether a storyboard changes the opacity: it does not appear by itself.
    pub has_own_opacity: bool,
}

pub struct Film {
    pub options: Options,
    pub texture: Option<Shown>,
    crop_start: Pair,
    crop_end: Pair,
    corners: [Corner; 4],
    /// What is seen when the corners are round.
    cut: Option<RoundArea>,
}

impl Film {
    pub fn new() -> Self {
        Self {
            options: Options {
                playback: Playback::default(),
                target: [0.0; 2],
                color: 0xFFFF_FFFF,
                round_corners: 0.0,
                saturation: 1.0,
                effect: Effect::Bump,
                is_max: false,
                is_min: false,
                has_effect: false,
                has_own_opacity: false,
            },
            texture: None,
            crop_start: [0.0; 2],
            crop_end: [1.0; 2],
            corners: [Corner::default(); 4],
            cut: None,
        }
    }

    fn image(&self, state: &State) -> Image {
        Image {
            size: state.place.size,
            target: self.options.target,
            padding: state.place.padding,
            origin: state.place.origin,
            crop_start: self.crop_start,
            crop_end: self.crop_end,
            is_max: self.options.is_max,
            is_min: self.options.is_min,
            is_tiled: false,
            is_drawing: false,
            flips_x: false,
            flips_y: false,
            starts_at_top: true,
        }
    }

    /// Finds its size for a video of this size.
    pub fn resize(&mut self, state: &mut State, video: Pair) {
        let mut image = self.image(state);
        image.resize(video);
        state.place.size = image.size;
        self.crop_start = image.crop_start;
        self.crop_end = image.crop_end;
    }

    /// The size for the other components.
    pub fn shown_size(&self, state: &State) -> Pair {
        self.image(state).shown_size()
    }

    pub fn update_corners(&mut self, state: &State, texture: Pair) {
        self.corners = self.image(state).corners(texture);
    }

    /// `is_in_shader`: the shader makes the corners round.
    pub fn update_cut(&mut self, state: &State, is_in_shader: bool) {
        let asked = self.options.round_corners;
        self.cut = (asked > 0.0 && !is_in_shader).then(|| {
            // They do not follow the padding
            let image = Image {
                padding: [0.0; 4],
                ..self.image(state)
            };
            let area = image.rounded();
            RoundArea {
                area,
                radius: radius(asked, [area[2], area[3]]),
            }
        });
    }

    /// Whether something of it is seen, so that its next picture is needed.
    pub fn is_seen(&self, state: &State, place: &Transform, canvas: &dyn Canvas) -> bool {
        let can_be_out = state.place.rotation == 0.0 && !self.options.is_min;
        video_opacity(self.options.playback.fade) != 0.0
            && (!can_be_out || canvas.shows(place, state.place.size))
    }

    /// The effect that shows it, if there is one now.
    pub fn effect_scale(&self) -> Option<f32> {
        let options = &self.options;
        let scale = effect_scale(options.effect, options.playback.fade);
        (options.has_effect && scale != 1.0).then_some(scale)
    }

    /// Its place in the parent, with the effect that shows it.
    pub fn transform(&self, state: &State) -> Transform {
        self.effect_scale().map_or(state.transform, |scale| {
            let mut place = state.place;
            place.scale *= scale;
            place.transform(self.shown_size(state))
        })
    }

    fn color(&self, state: &State) -> u32 {
        let own = f32::from(state.seen_opacity()) / 255.0;
        let opacity = if self.options.has_own_opacity {
            own
        } else {
            own * video_opacity(self.options.playback.fade)
        };
        fade(self.options.color, opacity)
    }
}

impl Default for Film {
    fn default() -> Self {
        Self::new()
    }
}

impl Widget for Film {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        if !self.texture.as_ref().is_some_and(|t| canvas.bind(t)) {
            return false;
        }
        let color = self.color(state);
        let vertices = self.corners.map(|corner| Vertex { corner, color });
        let radius = radius(self.options.round_corners, state.place.size);
        let look = Look {
            saturation: self.options.saturation,
            radius: if self.cut.is_some() { 0.0 } else { radius },
            cut: self.cut.unwrap_or_default(),
            is_cut: self.cut.is_some(),
            has_shader: true,
        };
        canvas.set_matrix(place);
        canvas.clip(true);
        canvas.picture(&vertices, &look);
        canvas.clip(false);
        true
    }

    fn property(&self, name: &[u8]) -> Option<Property<'_>> {
        Some(match name {
            b"color" => Property::Color(self.options.color),
            b"roundCorners" => Property::Number(self.options.round_corners),
            b"saturation" => Property::Number(self.options.saturation),
            _ => return None,
        })
    }

    /// Without the round corners: the picture that is there before the video has them too.
    fn set_property(&mut self, name: &[u8], value: &Property) -> bool {
        match (name, value) {
            (b"color", Property::Color(color)) => self.options.color = *color,
            (b"saturation", Property::Number(saturation)) => self.options.saturation = *saturation,
            _ => return false,
        }
        true
    }

    fn set_from_theme(&mut self, name: &[u8], value: &Property) {
        if let (b"effect", Property::Text(effect)) = (name, value) {
            self.options.effect = match &effect[..] {
                b"slideRight" => Effect::SlideRight,
                b"size" => Effect::Size,
                b"bump" => Effect::Bump,
                _ => Effect::None,
            };
        } else {
            self.set_property(name, value);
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
    fn appears() {
        let mut film = Film::new();
        let mut state = State::default();
        state.transform = state.place.transform([0.0; 2]);
        assert_eq!(film.color(&state), 0xFFFF_FF00);
        film.options.has_own_opacity = true;
        assert_eq!(film.color(&state), 0xFFFF_FFFF);

        state.place.size = [100.0, 50.0];
        film.options.playback.fade = 0.6;
        let scale = |film: &Film| film.transform(&state).0[0];
        assert_eq!(scale(&film), 1.0);
        film.options.has_effect = true;
        assert!(scale(&film) > 1.2);
        film.set_from_theme(b"effect", &Property::Text(b"slideRight"[..].into()));
        assert_eq!(scale(&film), 1.0);
    }

    #[test]
    fn fills_its_place() {
        let mut film = Film::new();
        let mut state = State::default();
        film.options.target = [200.0, 100.0];
        film.options.is_max = true;
        film.resize(&mut state, [50.0, 50.0]);
        assert_eq!(state.place.size, [100.0, 100.0]);
        film.update_corners(&state, [50.0, 50.0]);
        // The first line of a video is the one at the top
        assert_eq!(film.corners[0].texture, [0.0, 0.0]);
    }
}
