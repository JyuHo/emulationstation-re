//! The window of ES: its shortcuts, the help at the bottom, the frames per second, the pointer of the mouse, the picture
//! of the battery, and how long ES waits when nothing moves.

/// Whether an input is left out because only the first player can use the menus. `device` is the place of the pad, and
/// `first` is the one of the pad of the first player, if they have one.
pub fn is_other_player(device: i32, first: Option<i32>) -> bool {
    device >= 0 && device != first.unwrap_or(0)
}

/// What a shortcut of the keyboard does.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Shortcut {
    /// This is not a shortcut
    None,
    /// This is one, and there is nothing more to do
    Done,
    FullScreen,
    FrameRate,
    /// The views to look for errors
    Grid,
    Text,
    Image,
    Mouse,
}

/// The numbers of SDL.
const KEY_RETURN: i32 = 0x0d;
const KEY_F9: i32 = 0x4000_0042;

/// The shortcuts that work on every screen. `key` is the `SDL_Keycode`.
pub fn shortcut(key: i32, is_down: bool, has_alt: bool, has_control: bool) -> Shortcut {
    if key == KEY_RETURN && has_alt {
        // The release of this key is not the one of the button "OK"
        return if is_down {
            Shortcut::FullScreen
        } else {
            Shortcut::Done
        };
    }
    if !is_down {
        return Shortcut::None;
    }
    let letter = u8::try_from(key).unwrap_or(0);
    match (key, letter, has_control) {
        (KEY_F9, ..) => Shortcut::FrameRate,
        (_, b'g', true) => Shortcut::Grid,
        (_, b't', true) => Shortcut::Text,
        (_, b'i', true) => Shortcut::Image,
        (_, b'm', true) => Shortcut::Mouse,
        _ => Shortcut::None,
    }
}

/// A button and what it does, in the help.
#[derive(Clone, Copy, Debug)]
pub struct Prompt<'a> {
    pub button: &'a [u8],
    pub action: &'a [u8],
}

const ALL_WAYS: &[u8] = b"up/down/left/right";
const UP_DOWN: &[u8] = b"up/down";
const LEFT_RIGHT: &[u8] = b"left/right";

/// The help to show, in its order: the place of each prompt, and its button. A button is there once, and the directions
/// that do the same are one. `ok` and `back` are the buttons that the user chose.
pub fn help<'a>(prompts: &[Prompt<'a>], ok: &[u8], back: &[u8]) -> Vec<(usize, &'a [u8])> {
    let mut shown: Vec<(usize, &[u8])> = Vec::with_capacity(prompts.len());
    for (place, prompt) in prompts.iter().enumerate() {
        if prompts[..place]
            .iter()
            .any(|before| before.button == prompt.button)
        {
            continue;
        }
        let same = shown
            .iter_mut()
            .find(|(place, _)| prompts[*place].action == prompt.action);
        match same {
            Some((_, button))
                if matches!(
                    (*button, prompt.button),
                    (UP_DOWN, LEFT_RIGHT) | (LEFT_RIGHT, UP_DOWN)
                ) =>
            {
                *button = ALL_WAYS;
            }
            _ => shown.push((place, prompt.button)),
        }
    }
    let order = [
        ALL_WAYS, UP_DOWN, LEFT_RIGHT, ok, b"x", b"y", b"l", b"r", back, b"start", b"select",
    ];
    // From the last to the first. A button that is not there is as the first one
    let rank = |button| order.iter().rposition(|item| *item == button).unwrap_or(0);
    shown.sort_by_key(|(_, button)| std::cmp::Reverse(rank(*button)));
    shown
}

/// The picture of a button in the help.
pub fn help_picture(button: &[u8]) -> Option<&'static str> {
    Some(match button {
        UP_DOWN => ":/help/dpad_updown.svg",
        LEFT_RIGHT => ":/help/dpad_leftright.svg",
        ALL_WAYS => ":/help/dpad_all.svg",
        b"a" => ":/help/button_a.svg",
        b"b" => ":/help/button_b.svg",
        b"x" => ":/help/button_x.svg",
        b"y" => ":/help/button_y.svg",
        b"l" => ":/help/button_l.svg",
        b"r" => ":/help/button_r.svg",
        b"lr" => ":/help/button_lr.svg",
        b"start" => ":/help/button_start.svg",
        b"select" => ":/help/button_select.svg",
        b"F1" => ":/help/F1.svg",
        _ => return None,
    })
}

/// The text of the help on a narrow screen: only what it does first, without the details.
pub fn short_help(text: &[u8]) -> &[u8] {
    let end = text.iter().position(|byte| matches!(byte, b'/' | b'('));
    &text[..end.unwrap_or(text.len())]
}

/// The frames since the last time they were counted.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Frames {
    /// Milliseconds
    pub time: i32,
    pub count: i32,
    /// The time of a frame, when they were counted
    pub average: i32,
}

/// The time between two counts of the frames.
const COUNT_TIME: i32 = 250;

impl Frames {
    /// There is a new frame, `time` after the one before. Gives the frames, when it is time to count them.
    pub fn add(&mut self, time: i32) -> Option<Self> {
        self.time += time;
        self.count += 1;
        if self.time <= COUNT_TIME {
            return None;
        }
        self.average = self.time / self.count;
        let counted = *self;
        (self.time, self.count) = (0, 0);
        Some(counted)
    }

    /// The speed, for the user.
    pub fn speed(&self) -> String {
        let (time, count) = (self.time as f32, self.count as f32);
        format!("{:.1}fps, {:.2}ms", 1000.0 * count / time, time / count)
    }
}

/// The pointer of the mouse disappears when it has not moved for this time.
const POINTER_TIME: i32 = 5000;

/// Time goes by for the pointer of the mouse. `shown`: since when it has not moved, or less than 0 if it is not there.
/// Returns whether it disappears.
pub fn pointer_wait(shown: &mut i32, time: i32) -> bool {
    if *shown < 0 {
        return false;
    }
    *shown += time;
    let is_over = *shown > POINTER_TIME;
    if is_over {
        *shown = -1;
    }
    is_over
}

/// The picture of the battery. `pictures`: while it charges, then full, 75, 50, 25 and empty. The theme may not have
/// them all: the one below is used.
pub fn battery_picture<'a>(level: i32, is_charging: bool, pictures: &[&'a [u8]; 6]) -> &'a [u8] {
    let is_for = [
        is_charging,
        level > 75,
        level > 50,
        level > 25,
        level > 5,
        true,
    ];
    let found = pictures
        .iter()
        .zip(is_for)
        .find(|(picture, is_for)| *is_for && !picture.is_empty());
    found.map_or(b"", |(picture, _)| picture)
}

/// How long nothing moves before ES waits for an event, in milliseconds. -1 if it never does.
pub fn power_mode(name: &[u8]) -> i32 {
    match name {
        b"disabled" => -1,
        b"instant" => 200,
        b"enhanced" => 3000,
        _ => 10_000,
    }
}

/// The settings of the screensaver.
#[derive(Clone, Copy, Debug)]
pub struct Screensaver<'a> {
    pub behavior: &'a [u8],
    /// Before it starts. 0 if it never does
    pub time: i32,
    /// Between two of them
    pub video_time: i32,
    pub image_time: i32,
}

/// How long ES can wait before the screensaver starts, and while it is there. -1 if nothing has to happen.
pub fn power_timeouts(mode: i32, screensaver: &Screensaver) -> (i32, i32) {
    let before = |time: i32| time.wrapping_sub(mode);
    let start = if screensaver.time > 0 {
        before(screensaver.time)
    } else {
        -1
    };
    let next = match screensaver.behavior {
        b"random video" => before(screensaver.video_time),
        b"slideshow" => before(screensaver.image_time),
        _ => -1,
    };
    (start, next)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn players() {
        assert!(!is_other_player(-1, Some(2)) && !is_other_player(2, Some(2)));
        assert!(is_other_player(0, Some(2)) && is_other_player(1, None));
        assert!(!is_other_player(0, None));
    }

    #[test]
    fn shortcuts() {
        let shortcut = |key, down, alt, control| super::shortcut(key, down, alt, control);
        assert_eq!(
            shortcut(KEY_RETURN, true, true, false),
            Shortcut::FullScreen
        );
        assert_eq!(shortcut(KEY_RETURN, false, true, false), Shortcut::Done);
        assert_eq!(shortcut(KEY_RETURN, true, false, false), Shortcut::None);
        assert_eq!(shortcut(KEY_F9, true, false, false), Shortcut::FrameRate);
        assert_eq!(shortcut(KEY_F9, false, false, false), Shortcut::None);
        assert_eq!(shortcut(103, true, false, true), Shortcut::Grid);
        assert_eq!(shortcut(103, true, false, false), Shortcut::None);
    }

    #[test]
    fn helps() {
        let prompt = |(button, action): (&'static str, &'static str)| Prompt {
            button: button.as_bytes(),
            action: action.as_bytes(),
        };
        let prompts = [
            ("up/down", "choose"),
            ("a", "launch"),
            ("start", "menu"),
            ("left/right", "choose"),
            ("a", "again"),
            ("b", "back"),
            ("F1", "menu"),
        ]
        .map(prompt);
        let shown = help(&prompts, b"a", b"b");
        let buttons = shown.iter().map(|(place, button)| (*place, *button));
        let expected: [(usize, &[u8]); 5] = [
            (2, b"start"),
            (5, b"b"),
            (1, b"a"),
            (0, ALL_WAYS),
            (6, b"F1"),
        ];
        assert_eq!(buttons.collect::<Vec<_>>(), expected);
        assert_eq!(short_help(b"SAVE (HOLD) / STATES"), b"SAVE ");
        assert_eq!(help_picture(b"l2"), None);
    }

    #[test]
    fn frames() {
        let mut frames = Frames {
            time: 0,
            count: 0,
            average: 10,
        };
        assert!(frames.add(125).is_none() && frames.add(125).is_none());
        let counted = frames.add(50).unwrap();
        assert_eq!(counted.speed(), "10.0fps, 100.00ms");
        assert_eq!((frames.time, frames.count, frames.average), (0, 0, 100));
    }

    #[test]
    fn pointer() {
        let mut shown = -2;
        assert!(!pointer_wait(&mut shown, 9000) && shown == -2);
        shown = 0;
        assert!(!pointer_wait(&mut shown, 5000) && pointer_wait(&mut shown, 1));
        assert_eq!(shown, -1);
    }

    #[test]
    fn battery() {
        let pictures: [&[u8]; 6] = [b"charge", b"", b"75", b"50", b"25", b"0"];
        let picture = |level, is_charging| battery_picture(level, is_charging, &pictures);
        assert_eq!(
            (picture(90, true), picture(90, false)),
            (&b"charge"[..], &b"75"[..])
        );
        assert_eq!(
            (picture(26, false), picture(5, false)),
            (&b"50"[..], &b"0"[..])
        );
        assert_eq!(battery_picture(50, true, &[b""; 6]), b"");
    }

    #[test]
    fn power() {
        let screensaver = |behavior: &'static str, time| Screensaver {
            behavior: behavior.as_bytes(),
            time,
            video_time: 30_000,
            image_time: 9000,
        };
        assert_eq!(power_timeouts(200, &screensaver("dim", 0)), (-1, -1));
        let video = screensaver("random video", 60_000);
        assert_eq!(power_timeouts(power_mode(b""), &video), (50_000, 20_000));
        assert_eq!(
            power_timeouts(3000, &screensaver("slideshow", 1)),
            (-2999, 6000)
        );
    }
}
