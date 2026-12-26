//! The pictures and texts of the systems (the extras): which ones fade when another system comes, and the part of the
//! screen where they are drawn.

use std::collections::HashSet;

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

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(u8)]
pub enum Show {
    #[default]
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
pub fn old(old: &[Extra], new: &[Extra]) -> Vec<Show> {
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
pub fn new(old: &[Extra], new: &[Extra]) -> Vec<Show> {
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
pub fn area(place: [f32; 2], size: [f32; 2], screen: [i32; 2], is_horizontal: bool) -> Area {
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
pub enum Seen {
    Nothing,
    All,
    Part(Area),
}

/// `size` is the one of the area of the system.
pub fn seen(place: [f32; 2], size: [i32; 2], screen: [i32; 2]) -> Seen {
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
