//! The notifications of the window: the messages at the top of the screen, the progress of the downloads and the volume.
//! How long they are there, how they appear, and where they are.

use crate::component::{appearing, Pair};
use crate::component_state::State;
use crate::geometry::Transform;
use crate::widget::{Canvas, Widget};
use std::any::Any;

/// Milliseconds.
const DEFAULT_DURATION: i32 = 10_000;

/// How long a message stays. `wanted` is what the caller asks, and `seconds` is the setting of the user.
pub fn duration(wanted: i32, seconds: i32) -> i32 {
    match (wanted, seconds) {
        (1.., _) => wanted,
        (_, 3..=120) => seconds * 1000,
        _ => DEFAULT_DURATION,
    }
}

/// How a notification is drawn now.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Look {
    pub is_running: bool,
    /// From 0 to 255
    pub opacity: u8,
    /// From 0 to 1, how far it is gone
    pub gone: f32,
}

fn part_gone(alpha: i32) -> f32 {
    (f64::from((255 - alpha) as f32) / 255.0) as f32
}

/// The time that a message takes to appear, and to go.
const MESSAGE_FADE: i32 = 250;

/// A message, `elapsed` milliseconds after it appeared.
pub fn message(elapsed: i32, duration: i32) -> Look {
    if elapsed > duration || elapsed < 0 {
        return Look {
            is_running: false,
            opacity: 0,
            gone: 1.0,
        };
    }
    let (alpha, gone) = if elapsed <= MESSAGE_FADE {
        (elapsed * 255 / MESSAGE_FADE, 0.0)
    } else if elapsed >= duration - MESSAGE_FADE {
        let alpha = (duration - elapsed) * 255 / MESSAGE_FADE;
        (alpha, part_gone(alpha))
    } else {
        (255, 0.0)
    };
    // Fast, then slower. It goes a little too far, so that the end is reached
    let left = f64::from(1.0 - alpha as f32 / 255.0);
    let eased = 1.01 * ((1.0 - left.powf(3.0)) as f32).clamp(0.0, 1.0);
    Look {
        is_running: true,
        opacity: (eased.min(1.0) * 255.0) as u8,
        gone,
    }
}

/// A message at the top of the screen. C++ keeps its frame and its text.
pub struct Popup {
    /// The width and the height, in pixels.
    screen: Pair,
    duration: i32,
    /// When it was seen first.
    start: Option<i32>,
    pub look: Look,
}

impl Popup {
    pub fn new([width, height]: [i32; 2], duration: i32) -> Self {
        let look = Look {
            is_running: true,
            opacity: 0,
            gone: 0.0,
        };
        Self {
            screen: [width as f32, height as f32],
            duration,
            start: None,
            look,
        }
    }

    /// The room of a text of this size.
    pub fn text(&self, [width, height]: Pair) -> Pair {
        [
            width.min(self.screen[0] * 0.9),
            height.min(self.screen[1] * 0.2),
        ]
    }

    /// The window around a text of this size.
    pub fn size(&self, [width, height]: Pair) -> Pair {
        [
            width + (self.screen[0] * 0.03).trunc(),
            height + (self.screen[1] * 0.02).trunc(),
        ]
    }

    pub fn place(&self, width: f32, is_in_corner: bool) -> Pair {
        let x = if is_in_corner {
            self.screen[0] * 0.98 - width
        } else {
            self.screen[0] * 0.5 - width * 0.5
        };
        [x, self.screen[1] * 0.02]
    }

    /// `now`: the time in milliseconds.
    pub fn wait(&mut self, now: i32) -> Look {
        let start = *self.start.get_or_insert(now);
        self.look = message(now.wrapping_sub(start), self.duration);
        self.look
    }
}

impl Widget for Popup {
    /// Its frame and its text are its children.
    fn render(&mut self, _state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        if self.look.is_running {
            canvas.set_matrix(place);
        }
        self.look.is_running
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

/// The time that the progress of a download takes to appear, and to go.
const PROGRESS_FADE: i32 = 500;
/// The progress of a download is a little transparent.
const PROGRESS_OPACITY: i32 = 200;

/// The progress of a download, that stays until it is closed.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Progress {
    /// Since it appeared or was closed. -1 when it was just closed
    pub time: i32,
    pub opacity_at_end: i32,
    pub is_closing: bool,
    pub look: Look,
}

impl Progress {
    /// Time goes by. Its look has its new opacity.
    pub fn wait(&mut self, time: i32) {
        if self.is_closing && self.time == -1 {
            self.opacity_at_end = i32::from(self.look.opacity);
            self.time = 0;
            return;
        }
        // Not for ever: it would be too large in the end
        if self.time < 500_000 {
            self.time += time;
        }
        let is_fading = self.time <= PROGRESS_FADE;
        let left = (PROGRESS_FADE - self.time.min(PROGRESS_FADE)) * 255 / PROGRESS_FADE;
        let opacity = match (is_fading, self.is_closing) {
            (true, true) => left * self.opacity_at_end / 255,
            (true, false) => self.time * PROGRESS_OPACITY / PROGRESS_FADE,
            (false, _) => PROGRESS_OPACITY,
        };
        self.look = Look {
            is_running: self.look.is_running && (is_fading || !self.is_closing),
            opacity: opacity as u8,
            gone: if is_fading { part_gone(left) } else { 0.0 },
        };
    }
}

/// A message to put on the screen.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Message {
    pub height: f32,
    pub gone: f32,
    /// In the corner, or else in the middle
    pub is_in_corner: bool,
}

/// How high each message is. Those of the corner and those of the middle are two columns. A message that goes leaves its
/// place to the next ones.
pub fn message_places(top: f32, messages: &[Message]) -> Vec<f32> {
    let space = top.trunc();
    let mut columns = [top; 2];
    let place = |message: &Message| {
        let y = &mut columns[usize::from(message.is_in_corner)];
        let height = message.height + space;
        if message.gone != 0.0 {
            *y -= height * appearing(message.gone);
        }
        let place = *y;
        *y += height;
        place
    };
    messages.iter().map(place).collect()
}

/// The progress of a download to put on the screen.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct ProgressBox {
    pub size: [f32; 2],
    /// How far it has appeared, or how far it is gone if it is closing. 0 when it does not move
    pub moved: f32,
    pub is_closing: bool,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct ProgressPlace {
    pub position: [f32; 2],
    /// The part of the screen where it is drawn: left, top, width and height
    pub clip: [i32; 4],
    pub has_clip: bool,
}

/// Where the progress of each download is, one under the other on the right of the screen. They come from the right, and
/// go under the one above. `corner`: where the screen starts.
pub fn progress_places(
    screen: [i32; 2],
    corner: [i32; 2],
    boxes: &[ProgressBox],
) -> Vec<ProgressPlace> {
    let space = f64::from(screen[0]) * 0.01;
    let mut y = screen[1] as f32 * 0.02;
    let mut places = Vec::with_capacity(boxes.len());
    for item in boxes {
        let [width, height] = item.size;
        let x = screen[0] as f32 * 0.99 - width;
        let mut step = (f64::from(height) + space) as f32;
        let mut place = ProgressPlace {
            position: [x, y],
            ..ProgressPlace::default()
        };
        if item.moved != 0.0 {
            let moved = appearing(item.moved);
            if item.is_closing {
                place.position[1] = y - step * moved;
                step -= step * moved;
                // The first one goes above the screen
                let (top, more) = if places.is_empty() {
                    (0.0, y)
                } else {
                    (y, 0.0)
                };
                place.clip = [
                    (f64::from(corner[0] as f32 + x) - space) as i32,
                    (corner[1] as f32 + top) as i32,
                    (f64::from(width.trunc()) + 2.0 * space) as i32,
                    (height.trunc() + more) as i32,
                ];
                place.has_clip = true;
            } else {
                let left = f64::from(width) * (1.0 - f64::from(moved));
                place.position[0] = (f64::from(x) + left) as f32;
            }
        }
        places.push(place);
        y += step;
    }
    places
}

/// How long the volume is shown, and the time that it takes to go.
const VOLUME_TIME: i32 = 2650;
const VOLUME_FADE: i32 = 250;
/// The time between two looks at the volume.
const VOLUME_CHECK: i32 = 40;

/// The volume, shown for a while when it changes.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Volume {
    /// How long it has been shown, or -1
    pub shown: i32,
    pub since_check: i32,
    /// -1 when it is not known
    pub level: i32,
}

impl Volume {
    /// Returns whether it disappears.
    pub fn wait(&mut self, time: i32) -> bool {
        if self.shown < 0 {
            return false;
        }
        self.shown += time;
        let is_over = self.shown > VOLUME_TIME + VOLUME_FADE;
        if is_over {
            self.shown = -1;
        }
        is_over
    }

    /// Returns whether it is time to look at the volume again.
    pub fn is_check_time(&mut self, time: i32) -> bool {
        self.since_check += time;
        let is_time = self.since_check >= VOLUME_CHECK;
        if is_time {
            self.since_check = 0;
        }
        is_time
    }

    /// The volume is `level`. Returns whether it is a change to show: not the first time.
    pub fn set(&mut self, level: i32) -> bool {
        let is_change = self.level >= 0 && level != self.level;
        self.level = level;
        if is_change {
            self.shown = 0;
        }
        is_change
    }

    pub fn opacity(&self) -> i32 {
        255 - ((self.shown - VOLUME_TIME) * 255 / VOLUME_FADE).max(0)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn popup() {
        let mut popup = Popup::new([1000, 500], 1000);
        assert_eq!(popup.text([2000.0, 20.0]), [900.0, 20.0]);
        assert_eq!(popup.text([20.0, 200.0]), [20.0, 100.0]);
        assert_eq!(popup.size([100.0, 20.0]), [130.0, 30.0]);
        assert_eq!(popup.place(200.0, false), [400.0, 10.0]);
        assert_eq!(popup.place(200.0, true), [780.0, 10.0]);
        // the time starts when it is seen first
        assert!(popup.wait(70_000).is_running && popup.wait(71_000).is_running);
        assert!(!popup.wait(71_001).is_running && !popup.look.is_running);
    }

    #[test]
    fn durations() {
        assert_eq!((duration(1500, 5), duration(0, 5)), (1500, 5000));
        assert_eq!((duration(-1, 2), duration(-1, 121)), (10_000, 10_000));
    }

    #[test]
    fn messages() {
        let opacity = |elapsed| message(elapsed, 1000).opacity;
        assert_eq!((opacity(0), opacity(250), opacity(500)), (0, 255, 255));
        assert_eq!((opacity(1000), message(1000, 1000).gone), (0, 1.0));
        assert!(opacity(100) > 100 && opacity(100) < 255);
        assert_eq!(message(500, 1000).gone, 0.0);
        assert!(message(1000, 1000).is_running && !message(1001, 1000).is_running);
    }

    #[test]
    fn progress() {
        let look = Look {
            is_running: true,
            opacity: 200,
            gone: 0.0,
        };
        let mut progress = Progress {
            time: 0,
            opacity_at_end: 0,
            is_closing: false,
            look,
        };
        progress.wait(250);
        assert_eq!(progress.look.opacity, 100);
        progress.wait(251);
        assert_eq!(progress.look, look);
        (progress.is_closing, progress.time) = (true, -1);
        progress.wait(16);
        assert_eq!((progress.time, progress.look), (0, look));
        progress.wait(500);
        assert_eq!((progress.look.opacity, progress.look.gone), (0, 1.0));
        progress.wait(1);
        assert!(!progress.look.is_running);
    }

    #[test]
    fn columns() {
        let message = |height, gone, is_in_corner| Message {
            height,
            gone,
            is_in_corner,
        };
        let messages = [
            message(50.0, 0.0, false),
            message(30.0, 0.0, true),
            message(40.0, 0.0, false),
        ];
        assert_eq!(message_places(10.5, &messages), [10.5, 10.5, 70.5]);
        // The first one is gone: the next one has its place
        let messages = [message(50.0, 1.0, false), message(40.0, 0.0, false)];
        assert_eq!(message_places(10.0, &messages), [-50.0, 10.0]);
    }

    #[test]
    fn downloads() {
        let item = |moved, is_closing| ProgressBox {
            size: [100.0, 40.0],
            moved,
            is_closing,
        };
        let boxes = [item(0.0, false), item(1.0, true), item(0.0, false)];
        let places = progress_places([1000, 500], [0, 0], &boxes);
        let positions = places.iter().map(|place| place.position);
        assert_eq!(
            positions.collect::<Vec<_>>(),
            [[890.0, 10.0], [890.0, 10.0], [890.0, 60.0]]
        );
        assert_eq!(places[1].clip, [880, 60, 120, 40]);
        assert!(places[1].has_clip && !places[0].has_clip);
    }

    #[test]
    fn volume() {
        let mut volume = Volume {
            shown: -1,
            since_check: 0,
            level: -1,
        };
        assert!(!volume.set(50) && !volume.wait(10) && volume.set(55) && !volume.set(55));
        assert!(!volume.is_check_time(39) && volume.is_check_time(1) && !volume.is_check_time(1));
        assert!(!volume.wait(2775) && volume.opacity() == 128 && volume.wait(126));
        assert_eq!(volume.shown, -1);
    }
}
