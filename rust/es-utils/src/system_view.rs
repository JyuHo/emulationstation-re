//! The view of the systems: how it goes from one to another, with the pictures and texts of each one (its extras).

use crate::carousel;

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(u8)]
pub enum Transition {
    Fade,
    /// The new extras come from the side, and appear.
    FadeAndSlide,
    Slide,
    Instant,
}

impl Transition {
    /// The one of the settings, or the one of the theme if it is `auto`.
    pub fn new(chosen: &[u8], by_theme: &[u8]) -> Self {
        let known = |name: &[u8]| match name {
            b"fade" => Some(Self::Fade),
            b"fade & slide" => Some(Self::FadeAndSlide),
            b"slide" => Some(Self::Slide),
            b"instant" => Some(Self::Instant),
            _ => None,
        };
        match chosen {
            b"auto" => known(by_theme).unwrap_or(Self::Slide),
            _ => known(chosen).unwrap_or(Self::Instant),
        }
    }
}

/// A move from a system to another.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Move {
    /// `to` can be before the first system or after the last one.
    pub from: f32,
    pub to: f32,
    pub count: f32,
    pub transition: Transition,
    /// Whether the carousel moves too. It is on its new system at once otherwise.
    pub moves_carousel: bool,
}

/// Where the view is during a move.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Place {
    pub carousel: f32,
    pub extras: f32,
    /// How much the old extras are still there, from 1 to 0.
    pub fade: f32,
    /// How far the new extras still are from their place, from 1 to 0.
    pub shift: f32,
}

impl Move {
    /// `time` goes from 0 to 1.
    pub fn place(&self, time: f32) -> Place {
        let place = carousel::slide(self.from, self.to, self.count, time);
        let is_fade = matches!(self.transition, Transition::Fade | Transition::FadeAndSlide);
        Place {
            carousel: if self.moves_carousel { place } else { self.to },
            extras: if self.transition == Transition::Slide {
                place
            } else {
                self.to
            },
            fade: if is_fade { left(time, 5.0) } else { 0.0 },
            shift: if self.transition == Transition::FadeAndSlide {
                left(time, 3.0)
            } else {
                0.0
            },
        }
    }

    /// `asked` is the time of a move for the theme.
    pub fn duration(&self, asked: f32) -> f32 {
        if self.transition == Transition::Instant && !self.moves_carousel {
            1.0
        } else {
            asked
        }
    }
}

/// What is left of a move that slows down at its end.
fn left(time: f32, power: f64) -> f32 {
    let done = (1.0 - f64::from(1.0 - time).powf(power)) as f32;
    1.0 - (1.01 * done.clamp(0.0, 1.0)).min(1.0)
}

/// Where the new extras are during a move, for a view of one. They come from the side where their system is.
pub fn shift(old: i32, new: i32, count: i32, shift: f32) -> f32 {
    let last = count - 1;
    let is_forward = old < new && !(old == 0 && new == last) || new == 0 && old == last;
    let shift = shift / 48.0;
    if is_forward {
        shift
    } else {
        -shift
    }
}

/// The systems whose extras can be seen: both sides of a slide, the selected one and the one that disappears.
pub fn visible(extras: f32, cursor: i32, fading: i32, count: i32) -> Vec<i32> {
    let mut systems = Vec::new();
    if count == 0 {
        return systems;
    }
    let sides = [extras as i32, (extras + 0.99999) as i32].map(|system| system.rem_euclid(count));
    let others = [cursor, fading]
        .into_iter()
        .filter(|system| (0..count).contains(system));
    for system in sides.into_iter().chain(others) {
        if !systems.contains(&system) {
            systems.push(system);
        }
    }
    systems
}

/// The systems around this one, the closest ones last, and whether they are next to it.
pub fn neighbours(cursor: i32, count: i32) -> [(i32, bool); 5] {
    [-2, 2, -1, 1, 0].map(|by: i32| ((cursor + by).rem_euclid(count), by.abs() <= 1))
}

/// The first system of the next group, or of the one before. `groups` has the one of each system.
pub fn to_group(groups: &[&[u8]], cursor: usize, is_forward: bool) -> usize {
    let count = groups.len();
    // In the order of the move
    let others = |from: usize| {
        (1..count).map(move |by| if is_forward { from + by } else { from + count - by } % count)
    };
    let Some(system) = others(cursor).find(|system| groups[*system] != groups[cursor]) else {
        return cursor;
    };
    if is_forward {
        return system;
    }
    others(system)
        .take_while(|other| groups[*other] == groups[system])
        .last()
        .unwrap_or(system)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn transitions() {
        let new = |chosen: &str, theme: &str| Transition::new(chosen.as_bytes(), theme.as_bytes());
        assert_eq!(
            (
                new("auto", "fade"),
                new("auto", ""),
                new("fade & slide", "fade")
            ),
            (
                Transition::Fade,
                Transition::Slide,
                Transition::FadeAndSlide
            )
        );
        assert_eq!(
            (new("instant", "fade"), new("other", "fade")),
            (Transition::Instant, Transition::Instant)
        );
    }

    #[test]
    fn moves() {
        // From the last of 4 systems to the first one
        let slide = Move {
            from: 3.0,
            to: 4.0,
            count: 4.0,
            transition: Transition::Slide,
            moves_carousel: true,
        };
        assert_eq!(
            slide.place(0.0),
            Place {
                carousel: 3.0,
                extras: 3.0,
                fade: 0.0,
                shift: 0.0
            }
        );
        assert_eq!(
            slide.place(1.0),
            Place {
                carousel: 0.0,
                extras: 0.0,
                fade: 0.0,
                shift: 0.0
            }
        );
        let fade = Move {
            transition: Transition::FadeAndSlide,
            moves_carousel: false,
            ..slide
        };
        assert_eq!(
            fade.place(0.0),
            Place {
                carousel: 4.0,
                extras: 4.0,
                fade: 1.0,
                shift: 1.0
            }
        );
        assert_eq!(
            fade.place(1.0),
            Place {
                carousel: 4.0,
                extras: 4.0,
                fade: 0.0,
                shift: 0.0
            }
        );
        assert!(fade.place(0.3).fade < fade.place(0.3).shift);
        let instant = Move {
            transition: Transition::Instant,
            ..fade
        };
        assert_eq!(
            (instant.duration(400.0), fade.duration(400.0)),
            (1.0, 400.0)
        );
        assert_eq!(
            (
                shift(1, 2, 4, 48.0),
                shift(3, 0, 4, 48.0),
                shift(0, 3, 4, 48.0)
            ),
            (1.0, 1.0, -1.0)
        );
    }

    #[test]
    fn systems_around() {
        assert_eq!(
            (visible(3.2, 0, 2, 4), visible(-1.0, 3, -1, 4)),
            (vec![3, 0, 2], vec![3, 0])
        );
        assert_eq!(
            neighbours(0, 4),
            [(2, false), (2, false), (3, true), (1, true), (0, true)]
        );
    }

    #[test]
    fn groups() {
        let groups = ["nec", "nintendo", "nintendo", "sega", "sega", "nec"].map(str::as_bytes);
        let to = |cursor, is_forward| to_group(&groups, cursor, is_forward);
        assert_eq!((to(1, true), to(4, true), to(5, true)), (3, 5, 1));
        assert_eq!((to(3, false), to(1, false), to(5, false)), (1, 5, 3));
        assert_eq!(
            (
                to_group(&groups[1..3], 1, true),
                to_group(&groups[..1], 0, false)
            ),
            (1, 0)
        );
    }
}
