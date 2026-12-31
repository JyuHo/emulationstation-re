//! The main window: how long the user has done nothing, what is drawn and in which order, and the waits of its loop.

use crate::window::Frames;

/// The clock is written again after this time.
const CLOCK_TIME: i32 = 1000;

/// What the time and the user change in the window. The times are in milliseconds.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Rest {
    /// Since the last input
    pub idle: u32,
    /// Before the clock is written again
    pub clock: i32,
    pub is_sleeping: bool,
    /// The next update does not count the time that ES spent to load something
    pub is_next_short: bool,
}

impl Rest {
    /// Gives the time that goes by for what is in the window. `average`: the time of a frame.
    pub fn advance(&mut self, time: i32, average: i32) -> i32 {
        let time = if std::mem::take(&mut self.is_next_short) {
            time.min(average)
        } else {
            time
        };
        self.idle = self.idle.wrapping_add_signed(time);
        time
    }

    /// Whether the clock has to be written again.
    pub fn clock_is_late(&mut self, time: i32) -> bool {
        self.clock = self.clock.wrapping_sub(time);
        let is_late = self.clock <= 0;
        if is_late {
            self.clock = CLOCK_TIME;
        }
        is_late
    }

    /// Whether it is time for the screensaver. `limit` is 0 without one.
    pub fn is_long(&self, limit: u32) -> bool {
        limit != 0 && self.idle >= limit
    }

    /// Whether ES falls asleep now.
    pub fn falls_asleep(&mut self, limit: u32, is_allowed: bool) -> bool {
        let falls = is_allowed && !self.is_sleeping && self.is_long(limit);
        self.is_sleeping |= falls;
        falls
    }

    /// The user did something. Returns whether ES wakes up.
    pub fn wakes(&mut self) -> bool {
        self.idle = 0;
        std::mem::take(&mut self.is_sleeping)
    }
}

/// A page of the window, the last one is over the others.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Page {
    /// A message, or another small page that leaves the one below visible
    pub is_popup: bool,
    pub is_loading: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Layer {
    /// A page, by its place
    Page,
    /// The shade of the theme over the first page
    Shade,
    /// What is below a small page is blurred, if the user wants it
    Blur,
    /// There is no shade: its picture can go
    NoShade,
}

/// What to draw, from the bottom, with the place of the page. `has_picture`: the shade keeps a picture of the first page.
pub fn layers(pages: &[Page], has_picture: bool) -> Vec<(Layer, usize)> {
    let Some(top) = pages.len().checked_sub(1) else {
        return vec![(Layer::NoShade, 0)];
    };

    let mut layers = Vec::new();
    if !has_picture {
        layers.push((Layer::Page, 0));
    }
    if top == 0 {
        layers.push((Layer::NoShade, 0));
        return layers;
    }

    let Page {
        is_popup,
        is_loading,
    } = pages[top];
    let below = (top > 1).then_some((Layer::Page, top - 1));
    layers.extend(below.filter(|_| is_popup && !is_loading));
    layers.push((Layer::Shade, 0));
    layers.extend(below.filter(|_| is_loading));
    if is_popup {
        layers.push((Layer::Blur, 0));
    }
    layers.push((Layer::Page, top));
    layers
}

/// The first page to draw over a game: a message leaves the page below visible.
pub fn first_over_game(pages: &[Page]) -> usize {
    let top = pages.len().saturating_sub(1);
    match pages.last() {
        Some(page) if page.is_popup => top.saturating_sub(1),
        _ => top,
    }
}

/// What the developer sees with F9.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Statistics {
    /// In megabytes
    pub font_memory: f32,
    pub texture_memory: f32,
    pub cached_memory: f32,
    pub known_memory: f32,
    pub max_memory: usize,
    pub queued: i32,
    pub draws: u64,
    pub quads: u64,
    pub single_draws: u64,
    pub indexed_draws: u64,
}

pub fn statistics(frames: &Frames, now: &Statistics) -> String {
    format!(
        "{}\nFont VRAM: {:.2} Tex VRAM: {:.2} Cached Tex RAM: {:.2} Known Tex: {:.2} Max VRAM: {} Queued : {}\n\
         Draws: {} Quads: {} (single {}, indexed {})",
        frames.speed(),
        now.font_memory,
        now.texture_memory,
        now.cached_memory,
        now.known_memory,
        now.max_memory,
        now.queued,
        now.draws,
        now.quads,
        now.single_draws,
        now.indexed_draws
    )
}

/// How long the loop waits for an event, in milliseconds. 0: it does not wait, -1: until there is one.
/// `screensaver`: before it changes, 0 or less if it does not. `still`: since the last event.
pub fn wait(screensaver: i32, power_saver: Option<PowerSaver>, still: i32) -> Wait {
    if screensaver > 0 {
        return Wait {
            time: screensaver,
            is_standby: false,
        };
    }
    match power_saver.filter(|saver| still > saver.mode) {
        Some(saver) => Wait {
            time: saver.timeout,
            is_standby: true,
        },
        None => Wait {
            time: 0,
            is_standby: false,
        },
    }
}

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct PowerSaver {
    /// The time without any event before ES waits
    pub mode: i32,
    pub timeout: i32,
}

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Wait {
    pub time: i32,
    /// It is the power saver that waits
    pub is_standby: bool,
}

/// The time of a frame that is not drawn: nothing else slows the loop down.
const SKIPPED_FRAME: i32 = 16;

/// How long the loop sleeps after a frame that took `spent`. `limit`: frames by second, 0 without a limit.
pub fn pause(limit: i32, is_drawn: bool, spent: i32) -> i32 {
    let frame = match limit {
        1.. => (1000 + limit / 2) / limit,
        _ if is_drawn => return 0,
        _ => SKIPPED_FRAME,
    };
    let left = frame - spent;
    if (1..100).contains(&left) {
        left
    } else {
        0
    }
}

/// Whether ES keeps the X11 driver on KDE Wayland for the control center (the panel needs X11 activation).
pub fn prefer_x11_on_kde(
    has_video_driver: bool,
    has_es_wayland: bool,
    control_center: bool,
    desktop: &[u8],
    session: &[u8],
) -> bool {
    !has_video_driver
        && !has_es_wayland
        && control_center
        && desktop.windows(3).any(|part| part == b"KDE")
        && session == b"wayland"
}

/// Whether a video that has been playing for `total` milliseconds reaches its duration. The setting is in tenths of
/// a second.
pub fn video_should_stop(total: i32, duration: i32) -> bool {
    duration > 0 && i64::from(total) > i64::from(duration) * 100
}

#[cfg(test)]
mod tests {
    use super::*;

    const REST: Rest = Rest {
        idle: 0,
        clock: 0,
        is_sleeping: false,
        is_next_short: false,
    };

    #[test]
    fn rest() {
        let mut rest = REST;
        rest.is_next_short = true;
        assert_eq!(rest.advance(900, 16), 16);
        assert_eq!(rest.advance(900, 16), 900);
        assert!(!rest.is_long(0) && !rest.is_long(917) && rest.is_long(916));
        assert!(!rest.falls_asleep(916, false));
        assert!(rest.falls_asleep(916, true) && !rest.falls_asleep(916, true));
        assert!(rest.wakes() && !rest.wakes());
        assert_eq!(rest.idle, 0);
    }

    #[test]
    fn clock() {
        let mut rest = REST;
        assert!(rest.clock_is_late(16) && !rest.clock_is_late(999) && rest.clock_is_late(1));
    }

    #[test]
    fn order_of_the_layers() {
        let page = Page::default();
        let popup = Page {
            is_popup: true,
            ..page
        };
        let loading = Page {
            is_loading: true,
            ..page
        };
        let show = |pages: &[Page], has_picture| {
            layers(pages, has_picture)
                .into_iter()
                .map(|(layer, place)| match layer {
                    Layer::Page => place.to_string(),
                    Layer::Shade => "shade".to_string(),
                    Layer::Blur => "blur".to_string(),
                    Layer::NoShade => "none".to_string(),
                })
                .collect::<Vec<_>>()
                .join(" ")
        };
        assert_eq!(show(&[], false), "none");
        assert_eq!(show(&[page], false), "0 none");
        assert_eq!(show(&[page, page, page], false), "0 shade 2");
        assert_eq!(show(&[page, page, page], true), "shade 2");
        assert_eq!(show(&[page, popup], false), "0 shade blur 1");
        assert_eq!(show(&[page, page, popup], false), "0 1 shade blur 2");
        assert_eq!(show(&[page, page, loading], true), "shade 1 2");

        assert_eq!(first_over_game(&[page, page]), 1);
        assert_eq!(first_over_game(&[page, popup]), 0);
        assert_eq!(first_over_game(&[popup]), 0);
    }

    #[test]
    fn waits() {
        let saver = Some(PowerSaver {
            mode: 200,
            timeout: 5000,
        });
        assert_eq!(wait(30, saver, 900).time, 30);
        assert_eq!(wait(0, saver, 200).time, 0);
        assert!(wait(0, saver, 201).is_standby);
        assert_eq!(pause(60, true, 5), 12);
        assert_eq!(pause(0, true, 5), 0);
        assert_eq!(pause(0, false, 5), 11);
        assert_eq!(pause(5, true, 5), 0);
        assert_eq!(pause(60, true, 20), 0);
    }

    #[test]
    fn x11_on_kde_wayland() {
        assert!(prefer_x11_on_kde(false, false, true, b"KDE", b"wayland"));
        assert!(!prefer_x11_on_kde(true, false, true, b"KDE", b"wayland"));
        assert!(!prefer_x11_on_kde(false, true, true, b"KDE", b"wayland"));
        assert!(!prefer_x11_on_kde(false, false, false, b"KDE", b"wayland"));
        assert!(!prefer_x11_on_kde(false, false, true, b"GNOME", b"wayland"));
        assert!(!prefer_x11_on_kde(false, false, true, b"KDE", b"x11"));
        assert!(!prefer_x11_on_kde(false, false, true, b"", b""));
    }
    #[test]
    fn video_duration() {
        assert!(!video_should_stop(1000, 0));
        assert!(!video_should_stop(1000, 10));
        assert!(video_should_stop(1001, 10));
        assert!(!video_should_stop(100, 10));
    }
}
