//! The animations of the themes: how far each one is at a given time, and the colors in between.

use crate::theme::storyboard::Easing;
use std::f64::consts::PI;

/// How an animation goes. The times are in milliseconds.
#[derive(Clone, Copy)]
pub struct Rules {
    pub duration: i32,
    /// 0: without end.
    pub repeat: i32,
    pub auto_reverse: bool,
    pub easing: Easing,
}

/// Where an animation is.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Progress {
    pub time: i32,
    pub repeats: i32,
    pub is_reversed: bool,
}

/// What to show: 0 is the first value of the property, 1 the last one.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Shown {
    pub value: f32,
    pub is_ended: bool,
}

impl Progress {
    /// Moves the time. True at the end of a turn: once back at the start if the animation goes both ways.
    fn advance(&mut self, elapsed: i32, rules: &Rules) -> bool {
        self.time = if self.is_reversed {
            self.time.saturating_sub(elapsed)
        } else {
            self.time.saturating_add(elapsed)
        };
        if !self.is_reversed && self.time > rules.duration {
            self.is_reversed = rules.auto_reverse;
            self.time = if self.is_reversed { rules.duration } else { 0 };
            return !self.is_reversed;
        }
        if self.is_reversed && self.time < 0 {
            self.time = 0;
            self.is_reversed = false;
            return true;
        }
        false
    }

    /// Whether the turn that ends is the last one.
    fn is_last_turn(&mut self, repeat: i32) -> bool {
        if repeat > 1 {
            self.repeats += 1;
        }
        repeat == 1 || (repeat > 1 && self.repeats >= repeat)
    }

    pub fn update(&mut self, elapsed: i32, rules: &Rules) -> Shown {
        let is_ended = self.advance(elapsed, rules) && self.is_last_turn(rules.repeat);
        if is_ended || rules.duration == 0 {
            return Shown {
                value: if rules.auto_reverse { 0.0 } else { 1.0 },
                is_ended: true,
            };
        }
        let value = if self.time >= rules.duration {
            1.0
        } else {
            eased(self.time as f32 / rules.duration as f32, rules.easing)
        };
        Shown {
            value,
            is_ended: false,
        }
    }
}

/// How far the property is when `time` of the animation is over, both from 0 to 1.
pub fn eased(time: f32, easing: Easing) -> f32 {
    let left = time - 1.0;
    match easing {
        Easing::Linear => time,
        Easing::In => time * time,
        Easing::InCubic => time * time * time,
        Easing::InQuint => time * time * time * time * time,
        Easing::Out => -time * (time - 2.0),
        Easing::OutCubic => left * left * left + 1.0,
        Easing::OutQuint => left * left * left * left * left + 1.0,
        Easing::InOut => {
            let half = time * 2.0;
            if half < 1.0 {
                half * half / 2.0
            } else {
                let half = half - 1.0;
                -0.5 * (half * (half - 2.0) - 1.0)
            }
        }
        Easing::Bump => {
            let turn = PI * f64::from(time);
            ((turn / 2.0).sin() + turn.sin() / 2.0) as f32
        }
    }
}

/// Fast, then slower. It stops a little before the end: this is what the C++ code did, and the themes were made with it.
pub fn ease_out_cubic(time: f32) -> f32 {
    let left = f64::from(1.0 - time);
    (1.01 * ((1.0 - left.powf(3.0)) as f32).clamp(0.0, 1.0)).min(1.0)
}

/// The color between two others: 0 is the first one, 1 the second one. Beyond, each part stops at its limit.
pub fn mix_colors(first: u32, second: u32, percent: f32) -> u32 {
    let (first, second) = (first.to_be_bytes(), second.to_be_bytes());
    u32::from_be_bytes(std::array::from_fn(|i| {
        let from_first = f64::from(first[i]) * (1.0 - f64::from(percent));
        let from_second = f32::from(second[i]) * percent;
        (from_first + f64::from(from_second)) as u8
    }))
}

/// The time of a controller after a frame, and whether it is still in its delay.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct DelayStep {
    pub time: i32,
    pub is_waiting: bool,
}

/// Adds the elapsed time to a controller. The old code used signed overflow; the wrap is what a release
/// build did.
pub fn controller_delay(time: i32, delta_time: i32) -> DelayStep {
    let time = time.wrapping_add(delta_time);
    DelayStep {
        time,
        is_waiting: time < 0,
    }
}

/// Where an animation is at a time of its controller, and whether that is its end.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct ControllerProgress {
    pub value: f32,
    pub is_finished: bool,
}

/// The value that an animation receives, clamped from 0 to 1, and reversed when asked.
pub fn controller_progress(time: i32, duration: i32, reverse: bool) -> ControllerProgress {
    let t = (time as f32 / duration as f32).clamp(0.0, 1.0);
    ControllerProgress {
        value: if reverse { 1.0 - t } else { t },
        is_finished: t == 1.0,
    }
}

/// What follows the animations of a storyboard.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Next {
    /// Some of them are still running.
    Wait,
    End,
    Repeat,
}

/// `enabled`: how many animations the storyboard has, without those that the theme turned off. `repeat`: how many times
/// it is played, 0 without end. `played` counts them.
pub fn after_animations(finished: usize, enabled: usize, repeat: i32, played: &mut i32) -> Next {
    if enabled == 0 {
        return Next::End;
    }
    if finished < enabled {
        return Next::Wait;
    }
    if repeat > 1 {
        *played += 1;
    }
    let is_over = repeat == 1 || (repeat > 1 && *played >= repeat);
    if is_over {
        Next::End
    } else {
        Next::Repeat
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn rules(repeat: i32, auto_reverse: bool) -> Rules {
        Rules {
            duration: 100,
            repeat,
            auto_reverse,
            easing: Easing::Linear,
        }
    }

    /// What is shown after each step of 60 milliseconds, until the end.
    fn steps(rules: Rules) -> Vec<f32> {
        let mut progress = Progress::default();
        let mut values = Vec::new();
        while values.len() < 9 {
            let shown = progress.update(60, &rules);
            values.push(shown.value);
            if shown.is_ended {
                break;
            }
        }
        values
    }

    #[test]
    fn turns() {
        assert_eq!(steps(rules(1, false)), [0.6, 1.0]);
        assert_eq!(steps(rules(2, false)), [0.6, 0.0, 0.6, 1.0]);
        assert_eq!(steps(rules(1, true)), [0.6, 1.0, 0.4, 0.0]);
        assert_eq!(steps(rules(0, false)).len(), 9);
        let at_once = Rules {
            duration: 0,
            ..rules(0, false)
        };
        assert_eq!(steps(at_once), [1.0]);
    }

    #[test]
    fn easings() {
        let half = |easing| eased(0.5, easing);
        assert_eq!(half(Easing::In), 0.25);
        assert_eq!(half(Easing::Out), 0.75);
        assert_eq!(half(Easing::InOut), 0.5);
        assert_eq!(half(Easing::InCubic), 0.125);
        assert_eq!(half(Easing::OutQuint), 0.968_75);
        assert!(half(Easing::Bump) > 1.2);
    }

    #[test]
    fn colors() {
        assert_eq!(mix_colors(0x0000_00ff, 0xff80_00ff, 0.5), 0x7f40_00ff);
        assert_eq!(mix_colors(1, 2, 0.0), 1);
        assert_eq!(mix_colors(0x10f0_0010, 0x20ff_0000, 1.2), 0x23ff_0000);
    }

    #[test]
    fn storyboards() {
        let mut played = 0;
        assert_eq!(after_animations(1, 2, 1, &mut played), Next::Wait);
        assert_eq!(after_animations(2, 2, 1, &mut played), Next::End);
        assert_eq!(after_animations(2, 2, 0, &mut played), Next::Repeat);
        assert_eq!(after_animations(2, 2, 2, &mut played), Next::Repeat);
        assert_eq!(after_animations(2, 2, 2, &mut played), Next::End);
        // All of them are turned off: it is not repeated at each frame
        assert_eq!(after_animations(0, 0, 0, &mut played), Next::End);
    }
}
