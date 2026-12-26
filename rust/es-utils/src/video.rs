//! The playing of a video in the interface: when it starts, stops and appears.

use crate::image_layout::appearance;
use std::f64::consts::PI;

/// How long a video takes to appear, in milliseconds.
const FADE_TIME: u16 = 400;

#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Playback {
    /// From 0, not visible, to 1
    pub fade: f32,
    /// When a delayed video starts, on the clock of SDL
    pub start_time: u32,
    pub is_delayed: bool,
    pub is_playing: bool,
    /// It was asked for, and its first picture is not there yet
    pub is_waiting: bool,
}

/// What the component shows.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct View {
    /// The component is on the screen, and nothing hides it
    pub is_shown: bool,
    /// Only a menu above it hides it, or it is disabled: the video will go on
    pub is_only_covered: bool,
    /// Another video than the one that plays
    pub is_new: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Interruption {
    None,
    Pause,
    Stop,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Start {
    /// It was already asked for
    No,
    Later,
    Now,
}

impl Playback {
    /// Whether the video that plays has to stop.
    pub fn interruption(&mut self, view: View) -> Interruption {
        self.settle();
        self.is_delayed &= view.is_shown;
        if !self.is_playing && !self.is_waiting || view.is_shown && !view.is_new {
            return Interruption::None;
        }
        self.is_waiting = false;
        self.is_delayed = false;
        if !view.is_shown && view.is_only_covered && self.is_playing {
            Interruption::Pause
        } else {
            Interruption::Stop
        }
    }

    /// Starts a video, after `delay` milliseconds.
    pub fn start(&mut self, delay: u32, now: u32) -> Start {
        if self.is_playing || self.is_delayed || self.is_waiting {
            return Start::No;
        }
        if delay == 0 {
            self.is_waiting = true;
            return Start::Now;
        }
        self.is_delayed = true;
        self.fade = 0.0;
        self.start_time = now.wrapping_add(delay);
        Start::Later
    }

    /// Whether the delay of the video is over: it has to start.
    pub fn is_due(&mut self, now: u32) -> bool {
        if !self.is_delayed || self.is_waiting || self.start_time > now {
            return false;
        }
        self.is_delayed = false;
        self.is_playing = false;
        self.is_waiting = true;
        true
    }

    /// A video that plays is no longer waited for.
    pub fn settle(&mut self) {
        self.is_waiting &= !self.is_playing;
    }

    /// The first picture is there. A video without a delay is visible at once.
    pub fn started(&mut self, has_delay: bool) {
        self.is_waiting = false;
        self.is_playing = true;
        self.fade = if has_delay { 0.0 } else { 1.0 };
    }

    /// Makes it appear, `elapsed` milliseconds later.
    pub fn advance(&mut self, elapsed: i32) {
        if self.is_playing && self.fade < 1.0 {
            self.fade = (self.fade + elapsed as f32 / f32::from(FADE_TIME)).min(1.0);
        }
    }
}

/// `VideoVlcEffect` of `VideoVlcComponent.h`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Effect {
    None,
    Bump,
    Size,
    SlideRight,
}

/// The scale of a video that appears.
pub fn effect_scale(effect: Effect, fade: f32) -> f32 {
    if fade <= 0.0 || fade >= 1.0 {
        return 1.0;
    }
    let time = f64::from(fade);
    match effect {
        // Grows beyond its size, then comes back
        Effect::Bump => ((PI / 2.0 * time).sin() + (PI * time).sin() / 2.0) as f32,
        Effect::Size => {
            let left = f64::from(1.0 - fade);
            (1.01 * ((1.0 - left.powf(3.0)) as f32).clamp(0.0, 1.0)).min(1.0)
        }
        Effect::None | Effect::SlideRight => 1.0,
    }
}

/// The opacity of the picture that is there before the video, from 0 to 255. `own`: the one of the component.
/// With a storyboard, the storyboard has it.
pub fn snapshot_opacity(fade: f32, own: u8, has_storyboard: bool) -> f32 {
    appearance(fade)
        * if has_storyboard {
            255.0
        } else {
            f32::from(own)
        }
}

/// The subtitles that name the game of a video of the screensaver, that lasts `end` seconds. `is_always`: during the
/// whole video. If not: at its start, and at its end if it is long enough.
pub fn subtitles(game: &[u8], system: &[u8], end: i32, is_always: bool) -> Vec<u8> {
    let first_end = if is_always {
        end.to_string()
    } else {
        "08".to_owned()
    };
    let name = [game, b"\n<i>", system, b"</i>\n"].concat();
    let mut out = format!("1\n00:00:01,000 --> 00:00:{first_end},000\n").into_bytes();
    out.extend_from_slice(&name);
    out.push(b'\n');
    if !is_always && end > 12 {
        let start = end - 4;
        out.extend_from_slice(format!("2\n00:00:{start},000 --> 00:00:{end},000\n").as_bytes());
        out.extend_from_slice(&name);
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    const SHOWN: View = View {
        is_shown: true,
        is_only_covered: false,
        is_new: false,
    };

    #[test]
    fn delayed() {
        let mut video = Playback::default();
        assert_eq!(video.start(500, 1000), Start::Later);
        assert_eq!(video.start(500, 1100), Start::No);
        assert!(!video.is_due(1499));
        assert!(video.is_due(1500));
        assert!(!video.is_due(1501));
        video.started(true);
        assert_eq!(video.fade, 0.0);
        video.advance(100);
        assert_eq!(video.fade, 0.25);
        video.advance(1000);
        assert_eq!(video.fade, 1.0);
        assert_eq!(video.interruption(SHOWN), Interruption::None);
        assert_eq!(
            video.interruption(View {
                is_new: true,
                ..SHOWN
            }),
            Interruption::Stop
        );
    }

    #[test]
    fn hidden() {
        let covered = View {
            is_only_covered: true,
            ..View::default()
        };
        let mut video = Playback::default();
        assert_eq!(video.start(0, 0), Start::Now);
        assert_eq!(video.interruption(covered), Interruption::Stop);
        video.started(false);
        assert_eq!(video.fade, 1.0);
        assert_eq!(video.interruption(covered), Interruption::Pause);
        assert_eq!(video.interruption(View::default()), Interruption::Stop);

        let mut video = Playback::default();
        video.start(500, 0);
        assert_eq!(video.interruption(View::default()), Interruption::None);
        assert!(!video.is_due(600));
    }

    #[test]
    fn effects() {
        assert_eq!(effect_scale(Effect::Bump, 1.0), 1.0);
        assert!(effect_scale(Effect::Bump, 0.6) > 1.2);
        assert!(effect_scale(Effect::Size, 0.1) < 0.5);
        assert_eq!(effect_scale(Effect::SlideRight, 0.1), 1.0);
        assert_eq!(snapshot_opacity(0.0, 200, false), 200.0);
        assert_eq!(snapshot_opacity(1.0, 200, true), 0.0);
    }

    #[test]
    fn names() {
        let text = |end, is_always| {
            String::from_utf8(subtitles(b"Sonic", b"Mega Drive", end, is_always)).expect("a text")
        };
        assert_eq!(
            text(30, true),
            "1\n00:00:01,000 --> 00:00:30,000\nSonic\n<i>Mega Drive</i>\n\n"
        );
        assert_eq!(
            text(12, false),
            "1\n00:00:01,000 --> 00:00:08,000\nSonic\n<i>Mega Drive</i>\n\n"
        );
        assert!(text(30, false)
            .ends_with("\n\n2\n00:00:26,000 --> 00:00:30,000\nSonic\n<i>Mega Drive</i>\n"));
    }
}
