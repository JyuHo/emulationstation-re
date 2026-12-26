//! The logos of a carousel: which ones are seen, their place, their size and their opacity.

/// `CarouselType` of `CarouselComponent.h`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    Horizontal,
    Vertical,
    VerticalWheel,
    HorizontalWheel,
}

/// The side of the carousel where the logos are, across it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Side {
    /// Left or top
    Start,
    Center,
    /// Right or bottom
    End,
}

/// The first and the last places to draw: those that are seen, and a few more on the side where the carousel goes.
/// They can be before the start of the list or after its end.
pub fn range(camera: f32, shown: i32, count: i32, velocity: i32) -> (i32, i32) {
    let shown = shown.min(count);
    let (before, after) = match velocity {
        _ if shown == 1 && camera == 0.0 => (0, 0),
        ..=-1 => (-5, 1),
        0 => (-2, 2),
        1.. => (-1, 5),
    };
    let center = camera as i32;
    (center - shown / 2 + before, center + shown / 2 + after)
}

#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Carousel {
    pub size: [f32; 2],
    pub logo: [f32; 2],
    /// Chosen by the theme, less than 0 if it is not
    pub place: [f32; 2],
    /// The item that is in the middle. Between two of them while the carousel moves
    pub camera: f32,
    /// Of the selected logo
    pub scale: f32,
    /// How much the others move away from it
    pub scaled_spacing: f32,
    /// In degrees, from a logo to the next one of a wheel
    pub rotation: f32,
    pub min_opacity: f32,
    pub shown: i32,
    pub cursor: i32,
    pub count: i32,
    pub kind: Kind,
    pub side: Side,
}

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Logo {
    pub item: i32,
    pub x: f32,
    pub y: f32,
    pub scale: f32,
    /// In degrees
    pub rotation: f32,
    pub opacity: u8,
}

impl Carousel {
    /// The logos from the first place to the last one, in the order to draw them: the selected one is above the others.
    /// It is there several times if the carousel is short.
    pub fn logos(&self, first: i32, last: i32) -> Vec<Logo> {
        if self.count <= 0 {
            return Vec::new();
        }
        let (start, step) = self.lines();
        let logos = (first..=last).map(|place| self.logo(place, start, step));
        let (selected, mut logos): (Vec<_>, Vec<_>) =
            logos.partition(|logo| logo.item == self.cursor);
        logos.extend(selected);
        logos
    }

    /// The place of the first logo, then the way from one to the next. All the logos of a wheel are at the same place:
    /// they turn around a point that is far from them.
    fn lines(&self) -> ([f32; 2], [f32; 2]) {
        let along = usize::from(matches!(self.kind, Kind::Vertical | Kind::VerticalWheel));
        let across = 1 - along;
        let is_wheel = matches!(self.kind, Kind::VerticalWheel | Kind::HorizontalWheel);

        let mut step = [0.0; 2];
        if !is_wheel {
            let shown = self.shown.max(1) as f32;
            step[along] = (self.size[along] - self.logo[along] * shown) / shown + self.logo[along];
        }

        let camera = self.camera * step[along];
        let mut start = [0.0; 2];
        start[along] = (self.size[along] - self.logo[along]) / 2.0 - camera;
        start[across] = match self.side {
            Side::Start => self.logo[across] / 10.0,
            Side::Center => (self.size[across] - self.logo[across]) / 2.0,
            Side::End => self.size[across] - self.logo[across] * 1.1,
        };

        for (axis, (start, place)) in start.iter_mut().zip(self.place).enumerate() {
            if place >= 0.0 {
                *start = place - if axis == along { camera } else { 0.0 };
            }
        }
        (start, step)
    }

    fn logo(&self, place: i32, start: [f32; 2], step: [f32; 2]) -> Logo {
        let item = place.rem_euclid(self.count);
        let mut x = place as f32 * step[0] + start[0];

        let has_more_space =
            self.kind == Kind::Horizontal && self.scale != 1.0 && self.scaled_spacing != 0.0;
        if has_more_space && item != self.cursor {
            let more = (step[0] * self.scale - step[0]) / 2.0 * self.scaled_spacing;
            let is_before = place < self.cursor || (self.cursor == 0 && item > self.shown);
            x += if is_before { -more } else { more };
        }

        let distance = place as f32 - self.camera;
        let nearness = 1.0 - distance.abs();
        let scale = (1.0 + (self.scale - 1.0) * nearness)
            .max(1.0)
            .min(self.scale);
        let least = (self.min_opacity.clamp(0.0, 1.0) * 255.0) as i32;
        let opacity = least as f32 + (255 - least) as f32 * nearness;
        let opacity = (f64::from(opacity) + 0.5) as i32;
        Logo {
            item,
            x,
            y: place as f32 * step[1] + start[1],
            scale: scale / self.scale,
            rotation: self.rotation * distance,
            opacity: opacity.max(least).min(255) as u8,
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const CAROUSEL: Carousel = Carousel {
        size: [1000.0, 100.0],
        logo: [100.0, 50.0],
        place: [-1.0, -1.0],
        camera: 0.0,
        scale: 1.25,
        scaled_spacing: 0.0,
        rotation: 7.5,
        min_opacity: 0.5,
        shown: 5,
        cursor: 0,
        count: 10,
        kind: Kind::Horizontal,
        side: Side::Center,
    };

    #[test]
    fn seen_logos() {
        assert_eq!(range(4.0, 5, 10, 0), (0, 8));
        assert_eq!(range(4.0, 5, 10, 3), (1, 11));
        assert_eq!(range(4.0, 5, 10, -1), (-3, 7));
        assert_eq!(range(0.0, 5, 1, 0), (0, 0));
        assert_eq!(range(0.5, 5, 1, 0), (-2, 2));
    }

    #[test]
    fn horizontal() {
        let logos = CAROUSEL.logos(-1, 1);
        // The selected one is the last one
        let places: Vec<_> = logos
            .iter()
            .map(|logo| (logo.item, logo.x, logo.y))
            .collect();
        assert_eq!(
            places,
            [(9, 250.0, 25.0), (1, 650.0, 25.0), (0, 450.0, 25.0)]
        );
        assert_eq!((logos[2].scale, logos[2].opacity), (1.0, 255));
        assert_eq!((logos[0].scale, logos[0].opacity), (0.8, 127));

        let spaced = Carousel {
            scaled_spacing: 1.0,
            ..CAROUSEL
        }
        .logos(-1, 1);
        assert_eq!(
            (spaced[0].x, spaced[1].x, spaced[2].x),
            (225.0, 675.0, 450.0)
        );
        assert_eq!(
            Carousel {
                count: 0,
                ..CAROUSEL
            }
            .logos(-1, 1),
            []
        );
    }

    #[test]
    fn other_kinds() {
        let vertical = Carousel {
            size: [100.0, 1000.0],
            kind: Kind::Vertical,
            side: Side::Start,
            camera: 0.5,
            ..CAROUSEL
        };
        let logos = vertical.logos(0, 1);
        assert_eq!((logos[0].x, logos[0].y), (10.0, 575.0));
        assert_eq!((logos[1].x, logos[1].y), (10.0, 375.0));

        let wheel = Carousel {
            kind: Kind::VerticalWheel,
            place: [7.0, -1.0],
            ..vertical
        };
        let logos = wheel.logos(0, 1);
        assert_eq!(
            (logos[0].x, logos[0].y, logos[0].rotation),
            (7.0, 475.0, 3.75)
        );
        assert_eq!(
            (logos[1].x, logos[1].y, logos[1].rotation),
            (7.0, 475.0, -3.75)
        );
    }
}
