//! The pictures and texts of the systems (the extras): which ones fade when another system comes, and the part of the
//! screen where they are drawn.

use crate::geometry::Transform;
use crate::{system_stage, system_view};
use std::collections::HashSet;

/// The layers go from one to the other.
const FIRST_LAYER: f32 = i16::MIN as f32;
const LAST_LAYER: f32 = i16::MAX as f32;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    Other,
    /// Or a video
    Picture,
    Text,
}

#[derive(Clone, Copy, Debug)]
pub struct Extra<'a> {
    /// The path of a picture, or a text
    pub value: &'a [u8],
    pub kind: Kind,
    /// It is not in the layer that is drawn
    pub is_out: bool,
    /// It stays at its place when the systems move
    pub is_static: bool,
    pub is_background: bool,
    /// A small picture that is repeated over the whole screen
    pub is_wall: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Show {
    No,
    Yes,
    /// Appears or disappears
    Fade,
    /// The same, and comes from its side
    FadeAndMove,
}

/// What both systems show stays as it is: only what is different fades.
fn values<'a>(extras: &[Extra<'a>], kind: Kind) -> HashSet<&'a [u8]> {
    let seen = extras
        .iter()
        .filter(|extra| !extra.is_out && !extra.is_static && extra.kind == kind);
    seen.map(|extra| extra.value).collect()
}

/// The extras of the system that goes, drawn before those of the new one.
fn old(old: &[Extra], new: &[Extra]) -> Vec<Show> {
    let [pictures, texts] = [Kind::Picture, Kind::Text].map(|kind| values(new, kind));
    let show = |extra: &Extra| match extra.kind {
        _ if extra.is_out || extra.is_static => Show::No,
        Kind::Picture if !pictures.contains(extra.value) && !extra.is_background => Show::Fade,
        Kind::Picture if !pictures.contains(extra.value) || extra.is_wall => Show::Yes,
        Kind::Text if !texts.contains(extra.value) => Show::Fade,
        _ => Show::No,
    };
    old.iter().map(show).collect()
}

/// The extras of the system that comes.
fn new(old: &[Extra], new: &[Extra]) -> Vec<Show> {
    let [pictures, texts] = [Kind::Picture, Kind::Text].map(|kind| values(old, kind));
    let show = |extra: &Extra| match extra.kind {
        _ if extra.is_out => Show::No,
        _ if extra.is_static => Show::Yes,
        Kind::Picture if !pictures.contains(extra.value) => Show::FadeAndMove,
        Kind::Picture if extra.is_wall => Show::Fade,
        Kind::Text if !texts.contains(extra.value) => Show::Fade,
        _ => Show::Yes,
    };
    new.iter().map(show).collect()
}

/// A part of the screen: left, top, width and height.
pub type Area = [i32; 4];

fn round(value: f32) -> i32 {
    (f64::from(value) + 0.5) as i32
}

/// Where a system is drawn. It does not go over the end of the screen on the side it moves to. `place` is where the
/// view of the system is.
fn area(place: [f32; 2], size: [f32; 2], screen: [i32; 2], is_horizontal: bool) -> Area {
    let mut area = [place[0], place[1], size[0], size[1]].map(round);
    let axis = usize::from(!is_horizontal);
    let end = screen[axis] as f32;
    if place[axis] >= 0.0 && place[axis] <= end && place[axis] + size[axis] > end {
        area[2 + axis] = (end - place[axis]) as i32;
    }
    area
}

/// What is seen of an extra that does not move with its system.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Seen {
    Nothing,
    All,
    Part(Area),
}

/// `size` is the one of the area of the system.
fn seen(place: [f32; 2], size: [i32; 2], screen: [i32; 2]) -> Seen {
    let [width, height] = size;
    let left = |axis: usize| round(size[axis] as f32 + place[axis]);
    if place[0] > screen[0] as f32 || place[1] > screen[1] as f32 {
        Seen::Nothing
    } else if place[0] < 0.0 {
        match left(0) {
            0 => Seen::Nothing,
            width => Seen::Part([0, round(place[1]), width, height]),
        }
    } else if place[1] < 0.0 {
        match left(1) {
            0 => Seen::Nothing,
            height => Seen::Part([round(place[0]), 0, width, height]),
        }
    } else {
        Seen::All
    }
}

/// What the view of the systems draws, in this order.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Step {
    /// Only this part of the screen is drawn until the end of the clip.
    Clip(Area),
    EndOfClip,
    /// An extra of a system, by their numbers. `opacity` is the part of its own one that it keeps.
    Extra {
        system: usize,
        extra: usize,
        place: Transform,
        opacity: f32,
    },
    /// The pictures that are the same for all the systems.
    Backgrounds,
    Carousel,
    Information,
}

/// An extra and its layer.
#[derive(Clone, Copy, Debug)]
pub struct Layered<'a> {
    pub extra: Extra<'a>,
    pub layer: f32,
}

/// The view of the systems.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Scene {
    pub place: Transform,
    pub size: [f32; 2],
    pub screen: [i32; 2],
    pub cursor: i32,
    pub count: i32,
    /// The layers of the carousel and of the information
    pub carousel: f32,
    pub information: f32,
    pub is_horizontal: bool,
    /// Without it, only the selected system is drawn.
    pub is_shown: bool,
}

/// Draws the systems. `extras_of` gives the extras of a system, `is_seen` whether a system at this place is on the screen.
pub struct Drawing<'a, 'b> {
    pub scene: Scene,
    pub seen: system_stage::Seen,
    pub extras_of: &'b dyn Fn(i32) -> &'b [Layered<'a>],
    pub is_seen: &'b dyn Fn(&Transform) -> bool,
}

impl<'a> Drawing<'a, '_> {
    pub fn steps(&self) -> Vec<Step> {
        let Scene {
            carousel,
            information,
            ..
        } = self.scene;
        let mut middle = [Step::Carousel, Step::Information];
        let mut layers = [carousel, information];
        if carousel > information {
            middle.reverse();
            layers.reverse();
        }
        let mut steps = Vec::new();
        self.layer(FIRST_LAYER, layers[0], &mut steps);
        steps.extend([Step::Backgrounds, middle[0]]);
        self.layer(layers[0], layers[1], &mut steps);
        steps.push(middle[1]);
        self.layer(layers[1], LAST_LAYER, &mut steps);
        steps
    }

    fn extras(&self, system: i32, from: f32, to: f32) -> Vec<Extra<'a>> {
        if !(0..self.scene.count).contains(&system) {
            return Vec::new();
        }
        let extras = (self.extras_of)(system).iter();
        let extras = extras.map(|extra| Extra {
            is_out: extra.layer < from || extra.layer >= to,
            ..extra.extra
        });
        extras.collect()
    }

    /// The view moved by a number of systems.
    fn moved(&self, from: &Transform, systems: f32) -> Transform {
        let [width, height] = self.scene.size;
        let mut place = *from;
        place.translate(if self.scene.is_horizontal {
            [systems * width, 0.0, 0.0]
        } else {
            [0.0, systems * height, 0.0]
        });
        place
    }

    fn layer(&self, from: f32, to: f32, steps: &mut Vec<Step>) {
        let Scene {
            place,
            size,
            cursor,
            count,
            ..
        } = self.scene;
        let whole = size.map(|length| length as i32);
        steps.push(Step::Clip([0, 0, whole[0], whole[1]]));
        let extras = self.extras(cursor, from, to);
        let mut shows = vec![Show::Yes; extras.len()];
        let fading = self.seen.fading;
        if self.seen.fade != 0.0 {
            if (0..count).contains(&fading) && fading != cursor {
                let gone = self.extras(fading, from, to);
                shows = new(&gone, &extras);
                let corner = [place.0[12] as i32, place.0[13] as i32];
                steps.push(Step::Clip([corner[0], corner[1], whole[0], whole[1]]));
                self.gone(&old(&gone, &extras), steps);
                steps.push(Step::EndOfClip);
            } else {
                shows = new(&extras, &extras);
            }
        }
        let first = self.seen.extras as i32;
        let last = (self.seen.extras + 0.99999) as i32;
        for column in first..=last {
            let system = column.rem_euclid(count);
            if system == cursor {
                if self.seen.fade == 0.0 || system != fading {
                    self.system(system, column, &extras, &shows, steps);
                }
            } else if self.seen.fade == 0.0 && self.scene.is_shown {
                let extras = self.extras(system, from, to);
                self.system(
                    system,
                    column,
                    &extras,
                    &vec![Show::Yes; extras.len()],
                    steps,
                );
            }
        }
        steps.push(Step::EndOfClip);
    }

    fn gone(&self, shows: &[Show], steps: &mut Vec<Step>) {
        for (extra, show) in shows.iter().enumerate() {
            let opacity = match show {
                Show::Fade => self.seen.fade,
                Show::Yes => 1.0,
                _ => continue,
            };
            steps.push(Step::Extra {
                system: self.seen.fading as usize,
                extra,
                place: self.scene.place,
                opacity,
            });
        }
    }

    fn system(
        &self,
        system: i32,
        column: i32,
        extras: &[Extra],
        shows: &[Show],
        steps: &mut Vec<Step>,
    ) {
        let Scene {
            size,
            screen,
            cursor,
            count,
            is_horizontal,
            ..
        } = self.scene;
        let place = self.moved(&self.scene.place, column as f32 - self.seen.extras);
        if !(self.is_seen)(&place) {
            return;
        }
        let corner = [place.0[12], place.0[13]];
        let area = area(corner, size, screen, is_horizontal);
        steps.push(Step::Clip(area));
        for (index, (extra, show)) in extras.iter().zip(shows).enumerate() {
            if extra.is_out || *show == Show::No {
                continue;
            }
            let draw = |place, opacity| Step::Extra {
                system: system as usize,
                extra: index,
                place,
                opacity,
            };
            if extra.is_static {
                let whole = draw(self.scene.place, 1.0);
                match seen(corner, [area[2], area[3]], screen) {
                    Seen::Nothing => {}
                    Seen::All => steps.push(whole),
                    Seen::Part(part) => steps.extend([Step::Clip(part), whole, Step::EndOfClip]),
                }
                continue;
            }
            let mut place = place;
            if *show == Show::FadeAndMove && self.seen.shift != 0.0 {
                let by = system_view::shift(self.seen.fading, cursor, count, self.seen.shift);
                place = self.moved(&place, by);
            }
            let opacity = if *show == Show::Yes {
                1.0
            } else {
                1.0 - self.seen.fade
            };
            steps.push(draw(place, opacity));
        }
        steps.push(Step::EndOfClip);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn extra(kind: Kind, value: &str) -> Extra<'_> {
        Extra {
            value: value.as_bytes(),
            kind,
            is_out: false,
            is_static: false,
            is_background: false,
            is_wall: false,
        }
    }

    #[test]
    fn fades() {
        let picture = |value| extra(Kind::Picture, value);
        let text = |value| extra(Kind::Text, value);
        let wall = Extra {
            is_wall: true,
            ..picture("wall")
        };
        let back = Extra {
            is_background: true,
            ..picture("old back")
        };
        let still = Extra {
            is_static: true,
            ..picture("logo")
        };
        let before = [picture("nes"), text("same"), text("nes"), wall, back, still];
        let after = [
            picture("snes"),
            text("same"),
            text("snes"),
            wall,
            still,
            extra(Kind::Other, ""),
        ];

        let gone = [
            Show::Fade,
            Show::No,
            Show::Fade,
            Show::Yes,
            Show::Yes,
            Show::No,
        ];
        assert_eq!(old(&before, &after), gone);
        let come = [
            Show::FadeAndMove,
            Show::Yes,
            Show::Fade,
            Show::Fade,
            Show::Yes,
            Show::Yes,
        ];
        assert_eq!(new(&before, &after), come);

        let out = Extra {
            is_out: true,
            ..picture("snes")
        };
        assert_eq!(
            (old(&[out], &[]), new(&[], &[out])),
            (vec![Show::No], vec![Show::No])
        );
    }

    #[test]
    fn areas() {
        let size = [1280.0, 720.0];
        assert_eq!(area([0.0, 0.0], size, [1280, 720], true), [0, 0, 1280, 720]);
        assert_eq!(
            area([300.5, 0.0], size, [1280, 720], true),
            [301, 0, 979, 720]
        );
        assert_eq!(
            area([0.0, 300.5], size, [1280, 720], false),
            [0, 301, 1280, 419]
        );
        assert_eq!(
            area([-300.0, 0.0], size, [1280, 720], true),
            [-299, 0, 1280, 720]
        );

        let seen = |x, y| seen([x, y], [1280, 720], [1280, 720]);
        assert_eq!(
            (seen(0.0, 0.0), seen(1281.0, 0.0)),
            (Seen::All, Seen::Nothing)
        );
        assert_eq!(seen(-300.0, 0.0), Seen::Part([0, 0, 980, 720]));
        assert_eq!(seen(0.0, -300.0), Seen::Part([0, 0, 1280, 420]));
        assert_eq!(seen(-1280.0, 0.0), Seen::Nothing);
    }
}
