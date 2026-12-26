//! A carousel of logos: its place, its moves and the mouse. The logos are placed by
//! [`carousel_logos`](crate::carousel_logos), and drawn by C++.

use crate::carousel::{nearest, slide, Drag};
use crate::carousel_logos::{range, Carousel, Kind, Logo, Side};
use crate::component::Pair;
use crate::component_state::State;
use crate::geometry::{Rect, Transform};
use crate::widget::{Blend, Canvas, Widget};
use std::any::Any;

/// The logos to prepare before the selected one and after it, besides those that are shown.
const PREPARED: (i32, i32) = (5, 1);

/// What the theme asks for.
#[derive(Clone, Debug, PartialEq)]
#[repr(C)]
pub struct Options {
    /// The size of a logo.
    pub logo: Pair,
    /// Less than 0 if the theme does not choose it.
    pub place: Pair,
    /// Of the selected logo.
    pub scale: f32,
    /// How much the others move away from it.
    pub scaled_spacing: f32,
    /// In degrees, from a logo to the next one of a wheel.
    pub rotation: f32,
    pub min_opacity: f32,
    pub shown: i32,
    /// Behind the logos.
    pub color: u32,
    pub color_end: u32,
    pub is_horizontal: bool,
    pub kind: Kind,
    pub side: Side,
}

impl Default for Options {
    fn default() -> Self {
        Self {
            logo: [0.0; 2],
            place: [-1.0; 2],
            scale: 1.2,
            scaled_spacing: 0.0,
            rotation: 7.5,
            min_opacity: 0.5,
            shown: 3,
            color: 0,
            color_end: 0,
            is_horizontal: false,
            kind: Kind::Vertical,
            side: Side::Center,
        }
    }
}

/// A move to an item: it can go over an end.
#[derive(Clone, Copy, Default)]
struct Way {
    from: f32,
    to: f32,
    count: f32,
}

/// The button of the mouse that is kept.
#[derive(Clone, Copy)]
struct Press {
    /// The item that was selected. None once the mouse has moved.
    item: Option<i32>,
    place: [i32; 2],
}

#[derive(Default)]
pub struct CarouselView {
    pub options: Options,
    count: i32,
    cursor: i32,
    /// How fast it goes, and in which direction.
    velocity: i32,
    /// The item that is in the middle. Between two of them while the carousel moves.
    pub camera: f32,
    way: Way,
    press: Option<Press>,
}

impl CarouselView {
    pub fn set_items(&mut self, count: i32, cursor: i32, velocity: i32) {
        self.count = count;
        self.cursor = cursor;
        self.velocity = velocity;
    }

    /// The first place to draw and the last one.
    fn range(&self) -> (i32, i32) {
        range(self.camera, self.options.shown, self.count, self.velocity)
    }

    /// The first item that is seen, and how many follow it. Each one is counted once.
    pub fn seen(&self) -> [i32; 2] {
        if self.count <= 0 {
            return [0, 0];
        }
        let (first, last) = self.range();
        [
            first.rem_euclid(self.count),
            (last - first + 1).min(self.count),
        ]
    }

    /// The items around the selected one, whose logos will soon be seen.
    pub fn prepared(&self) -> impl Iterator<Item = i32> + '_ {
        let shown = self.options.shown.min(self.count);
        let (before, after) = if shown == 1 { (0, 0) } else { PREPARED };
        let first = self.cursor - shown / 2 - before;
        let last = self.cursor + shown / 2 + after;
        (first..=last)
            .filter(|_| self.count > 0)
            .map(|place| place.rem_euclid(self.count))
    }

    pub fn logos(&self, size: Pair) -> Vec<Logo> {
        let options = &self.options;
        let carousel = Carousel {
            size,
            logo: options.logo,
            place: options.place,
            camera: self.camera,
            scale: options.scale,
            scaled_spacing: options.scaled_spacing,
            rotation: options.rotation,
            min_opacity: options.min_opacity,
            shown: options.shown,
            cursor: self.cursor,
            count: self.count,
            kind: options.kind,
            side: options.side,
        };
        let (first, last) = self.range();
        carousel.logos(first, last)
    }

    /// Gets ready to go to the selected item.
    pub fn aim(&mut self) {
        let count = self.count as f32;
        self.way = Way {
            from: self.camera,
            to: nearest(self.camera, self.cursor as f32, count),
            count,
        };
    }

    /// `time`: from 0 to 1. Goes there at once when it does not slide.
    pub fn go(&mut self, time: f32, slides: bool) {
        let Way { from, to, count } = self.way;
        self.camera = if slides {
            slide(from, to, count, time)
        } else {
            to
        };
    }

    pub fn press(&mut self, place: [i32; 2]) {
        self.press = Some(Press {
            item: Some(self.cursor),
            place,
        });
    }

    /// True if this is a click.
    pub fn release(&mut self) -> bool {
        self.press
            .take()
            .is_some_and(|press| press.item == Some(self.cursor))
    }

    /// The mouse moves with its button pressed. Gives the item to select when it changes.
    pub fn drag(&mut self, place: [i32; 2], size: Pair) -> Option<i32> {
        let Options { kind, shown, .. } = self.options;
        let along = usize::from(matches!(kind, Kind::Vertical | Kind::VerticalWheel));
        let can_move = self.count > 0 && size[along] > 0.0;
        let press = self.press.as_mut().filter(|_| can_move)?;
        let drag = Drag {
            by: press.place[along] - place[along],
            length: size[along],
            shown,
            is_wheel: matches!(kind, Kind::VerticalWheel | Kind::HorizontalWheel),
        };
        *press = Press { item: None, place };
        let (camera, item) = drag.go(self.camera, self.count);
        self.camera = camera;
        (item != self.cursor).then_some(item)
    }

    /// Whether it is not on its selected item, once the mouse has moved it.
    pub fn is_away(&self) -> bool {
        self.camera != self.cursor as f32
    }
}

impl Widget for CarouselView {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        let size = state.place.size;
        if self.count == 0 || !canvas.shows(place, size) {
            return false;
        }
        canvas.push_area(Rect::of_component(place, size[0], size[1]));
        canvas.set_matrix(place);
        let colors = [self.options.color, self.options.color_end];
        if colors != [0, 0] {
            let area = [0.0, 0.0, size[0], size[1]];
            canvas.gradient(area, colors, self.options.is_horizontal, Blend::Normal);
        }
        true
    }

    fn render_over(&mut self, _state: &State, _place: &Transform, canvas: &mut dyn Canvas) {
        canvas.pop_area();
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn carousel(count: i32, cursor: i32) -> CarouselView {
        let mut carousel = CarouselView::default();
        carousel.set_items(count, cursor, 0);
        carousel
    }

    #[test]
    fn items() {
        let mut view = carousel(20, 0);
        assert_eq!((view.seen(), view.prepared().count()), ([17, 7], 9));
        assert_eq!(view.prepared().next(), Some(14));
        view.options.shown = 1;
        assert_eq!(view.prepared().collect::<Vec<_>>(), [0]);
        assert_eq!(carousel(4, 0).seen(), [1, 4]);
        assert_eq!(
            (carousel(0, 0).seen(), carousel(0, 0).prepared().count()),
            ([0, 0], 0)
        );
    }

    #[test]
    fn moves() {
        let mut carousel = carousel(10, 9);
        carousel.aim();
        carousel.go(0.0, true);
        assert_eq!((carousel.camera, carousel.is_away()), (0.0, true));
        carousel.go(1.0, true);
        assert_eq!((carousel.camera, carousel.is_away()), (9.0, false));
        carousel.set_items(10, 0, 0);
        carousel.aim();
        carousel.go(0.0, false);
        assert_eq!(carousel.camera, 10.0);
    }

    #[test]
    fn mouse() {
        let mut carousel = carousel(10, 0);
        let size = [90.0, 300.0];
        assert_eq!(carousel.drag([0, 0], size), None);
        carousel.press([5, 100]);
        assert!(carousel.release() && !carousel.release());
        carousel.press([5, 100]);
        assert_eq!(
            (carousel.drag([80, 90], size), carousel.camera),
            (None, 0.1)
        );
        assert_eq!(carousel.drag([80, 0], size), Some(1));
        assert!(!carousel.release());
    }
}
