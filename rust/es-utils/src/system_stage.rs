//! The stage of the systems: the move from a system to another, and the information about it that goes and comes back.

use crate::carousel;
use crate::system_view::{Move, Transition};

/// Where the view is.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Seen {
    /// The places among the systems. They can be between two systems.
    pub carousel: f32,
    pub extras: f32,
    /// How much the extras of the last system are still there, from 1 to 0.
    pub fade: f32,
    /// How far the new extras still are from their place, from 1 to 0.
    pub shift: f32,
    /// The system whose extras fade, or -1.
    pub fading: i32,
}

/// A system that is selected.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Selection {
    pub cursor: i32,
    pub count: i32,
    /// The time of a move, and the one before the information comes back, for the theme
    pub time: f32,
    pub information_wait: f32,
    pub transition: Transition,
    pub moves_carousel: bool,
    /// From 0 to 255
    pub information_opacity: u8,
    /// The theme shows the information by itself.
    pub has_storyboard: bool,
}

/// What a selection changes.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Change {
    /// The view is not on this system yet.
    pub is_moving: bool,
    /// The system is not the last one.
    pub is_new: bool,
    /// The move before this one was not over.
    pub is_interrupted: bool,
    pub last: i32,
}

/// What the view does after a frame.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Update {
    pub information_opacity: u8,
    pub has_information_opacity: bool,
    /// The information cannot be seen: its text can change.
    pub is_information_gone: bool,
    /// Only the extras of the selected system are still seen.
    pub is_arrived: bool,
}

#[derive(Clone, Copy)]
struct Timer {
    /// In milliseconds. Below 0 while it waits.
    time: i32,
    duration: i32,
}

impl Timer {
    /// From 0 to 1, when it is over. Nothing while it waits.
    fn advance(&mut self, time: i32) -> Option<f32> {
        self.time = self.time.saturating_add(time);
        if self.time < 0 {
            None
        } else if self.time >= self.duration {
            Some(1.0)
        } else {
            Some(self.time as f32 / self.duration as f32)
        }
    }
}

pub struct Stage {
    pub seen: Seen,
    /// The last system that was selected, or -1 to move to the next one even if it is the same.
    last: i32,
    motion: Option<(Timer, Move, i32)>,
    /// The information goes from this opacity, from 0 to 1.
    leaving: Option<(Timer, f32)>,
    coming: Option<Timer>,
}

impl Default for Stage {
    fn default() -> Self {
        Self {
            seen: Seen {
                carousel: 0.0,
                extras: 0.0,
                fade: 0.0,
                shift: 0.0,
                fading: -1,
            },
            last: 0,
            motion: None,
            leaving: None,
            coming: None,
        }
    }
}

fn opacity(from: f32, to: f32, part: f32) -> u8 {
    ((from + (to - from) * part) * 255.0) as u8
}

impl Stage {
    /// The next selection is a new one, even if it is the same system.
    pub fn forget(&mut self) {
        self.last = -1;
    }

    pub fn is_forgotten(&self) -> bool {
        self.last == -1
    }

    pub fn select(&mut self, selection: &Selection) -> Change {
        self.change_information(selection);
        let count = selection.count as f32;
        let to = carousel::nearest(self.seen.carousel, selection.cursor as f32, count);
        if to == self.seen.carousel && to == self.seen.extras {
            return Change::default();
        }
        let last = self.last;
        let is_new = last != selection.cursor;
        let mut change = Change {
            is_moving: true,
            is_new,
            is_interrupted: false,
            last,
        };
        if !is_new {
            return change;
        }
        self.last = selection.cursor;
        change.is_interrupted = self.motion.is_some();
        self.arrive();
        let motion = Move {
            from: self.seen.carousel,
            to,
            count,
            transition: selection.transition,
            moves_carousel: selection.moves_carousel,
        };
        let timer = Timer {
            time: 0,
            duration: motion.duration(selection.time) as i32,
        };
        self.motion = Some((timer, motion, last));
        change
    }

    fn change_information(&mut self, selection: &Selection) {
        let is_fast =
            selection.transition == Transition::Instant || selection.information_wait == 0.0;
        let from = f32::from(selection.information_opacity) / 255.0;
        let times = if is_fast {
            (10.0, 10, 0)
        } else {
            (150.0, 300, selection.information_wait as i32)
        };
        let timer = Timer {
            time: 0,
            duration: (from * times.0) as i32,
        };
        self.leaving = Some((timer, from));
        self.coming = (!selection.has_storyboard).then_some(Timer {
            time: -times.2,
            duration: times.1,
        });
    }

    fn arrive(&mut self) {
        self.motion = None;
        self.seen.fade = 0.0;
        self.seen.shift = 0.0;
        self.seen.fading = -1;
    }

    pub fn update(&mut self, time: i32) -> Update {
        self.advance([time; 3])
    }

    /// At once at the end of the move, with the information.
    pub fn finish(&mut self) -> Update {
        let left = |timer: Timer| timer.duration.saturating_sub(timer.time);
        self.advance([
            self.motion.map_or(0, |(timer, ..)| left(timer)),
            self.leaving.map_or(0, |(timer, _)| left(timer)),
            self.coming.map_or(0, left),
        ])
    }

    fn advance(&mut self, times: [i32; 3]) -> Update {
        let mut update = Update::default();
        if let Some((timer, motion, last)) = &mut self.motion {
            if let Some(part) = timer.advance(times[0]) {
                let place = motion.place(part);
                let is_fade = matches!(
                    motion.transition,
                    Transition::Fade | Transition::FadeAndSlide
                );
                self.seen = Seen {
                    carousel: place.carousel,
                    extras: place.extras,
                    fade: place.fade,
                    shift: place.shift,
                    fading: if is_fade { *last } else { -1 },
                };
                if part == 1.0 {
                    self.arrive();
                    update.is_arrived = true;
                }
            }
        }
        if let Some((timer, from)) = &mut self.leaving {
            if let Some(part) = timer.advance(times[1]) {
                update.information_opacity = opacity(*from, 0.0, part);
                update.has_information_opacity = true;
                if part == 1.0 {
                    self.leaving = None;
                    update.is_information_gone = true;
                }
            }
        }
        if let Some(timer) = &mut self.coming {
            if let Some(part) = timer.advance(times[2]) {
                update.information_opacity = opacity(0.0, 1.0, part);
                update.has_information_opacity = true;
                if part == 1.0 {
                    self.coming = None;
                }
            }
        }
        update
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn selection(cursor: i32, transition: Transition) -> Selection {
        Selection {
            cursor,
            count: 5,
            time: 400.0,
            information_wait: 1000.0,
            transition,
            moves_carousel: true,
            information_opacity: 255,
            has_storyboard: false,
        }
    }

    #[test]
    fn slides_by_the_shortest_way() {
        let mut stage = Stage::default();
        let change = stage.select(&selection(4, Transition::Slide));
        assert!(change.is_moving && change.is_new && !change.is_interrupted);
        stage.update(100);
        assert!(stage.seen.extras > 4.0 && stage.seen.extras < 5.0);
        assert!(stage.finish().is_arrived);
        assert_eq!(stage.seen.extras, 4.0);
        assert_eq!(
            stage.select(&selection(4, Transition::Slide)),
            Change::default()
        );
    }

    #[test]
    fn a_fade_ends_without_the_last_system() {
        let mut stage = Stage::default();
        stage.select(&selection(1, Transition::Fade));
        stage.update(50);
        assert_eq!(stage.seen.fading, 0);
        assert!(stage.seen.fade > 0.0 && stage.seen.fade < 1.0);
        assert!(stage.select(&selection(2, Transition::Fade)).is_interrupted);
        stage.finish();
        assert_eq!((stage.seen.fading, stage.seen.fade), (-1, 0.0));
    }

    #[test]
    fn the_information_leaves_then_comes_back() {
        let mut stage = Stage::default();
        stage.select(&selection(1, Transition::Slide));
        let gone = stage.update(150);
        assert!(gone.is_information_gone && gone.information_opacity == 0);
        assert!(!stage.update(700).has_information_opacity);
        assert_eq!(stage.update(450).information_opacity, 255);
    }

    #[test]
    fn a_forgotten_system_is_new_again() {
        let mut stage = Stage::default();
        stage.select(&selection(3, Transition::Slide));
        stage.forget();
        assert!(stage.is_forgotten());
        assert!(stage.select(&selection(3, Transition::Slide)).is_new);
        assert!(!stage.is_forgotten());
    }
}
