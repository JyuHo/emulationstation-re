//! The window of a message, with its icon and its buttons.

use crate::component::Pair;
use crate::component_state::State;
use crate::geometry::Transform;
use crate::menu_layout::Screen;
use crate::widget::{Canvas, Widget};
use std::any::Any;

#[derive(Clone, Copy, Debug)]
#[repr(u8)]
pub enum Icon {
    Automatic,
    Information,
    Question,
    Warning,
    Error,
}

/// What the text and the buttons tell about the message.
#[derive(Clone, Copy, Debug, Default)]
#[repr(C)]
pub struct Hints {
    /// There is a question mark in the text.
    pub is_question: bool,
    /// The first button is "yes".
    pub is_yes: bool,
    /// The first button is "ok".
    pub is_ok: bool,
    pub has_choice: bool,
}

/// The sizes of what is in the window.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Parts {
    pub text: Pair,
    pub buttons: Pair,
    /// 0 if there is no picture.
    pub picture: f32,
}

/// What the player does.
#[derive(Clone, Copy, Debug, Default)]
#[repr(C)]
pub struct Press {
    pub is_keyboard: bool,
    /// The keys of the device are known.
    pub is_configured: bool,
    pub is_down: bool,
    /// Return, escape or space.
    pub is_plain_key: bool,
    /// The button to go back.
    pub is_back: bool,
    pub is_button: bool,
}

/// The window. C++ keeps its frame, its text and its buttons.
pub struct MessageWindow {
    /// The button that is pressed to go back.
    back: usize,
}

impl MessageWindow {
    /// `refuses`: for each button, whether it is "ok" or "no". Else the last one is taken.
    pub fn new(refuses: &[bool]) -> Self {
        let last = refuses.len().saturating_sub(1);
        let back = refuses.iter().position(|is_no| *is_no).unwrap_or(last);
        Self { back }
    }

    /// The button that this presses, besides the one that is selected.
    pub fn button(&self, press: Press) -> Option<usize> {
        // a message can come before anything is configured
        let is_known = press.is_configured;
        let closes = (press.is_keyboard && !is_known && press.is_down && press.is_plain_key)
            || (press.is_back && press.is_down)
            || (!is_known && press.is_button);
        closes.then_some(self.back)
    }
}

impl Widget for MessageWindow {
    /// All of it is in its children.
    fn render(&mut self, _state: &State, _place: &mut Transform, _canvas: &mut dyn Canvas) -> bool {
        true
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

/// The picture of the message, or nothing if it is a plain text.
pub fn picture(icon: Icon, hints: Hints) -> Option<&'static str> {
    match icon {
        Icon::Information => Some(":/info.svg"),
        Icon::Question => Some(":/question.svg"),
        Icon::Warning => Some(":/warning.svg"),
        Icon::Error => Some(":/alert.svg"),
        Icon::Automatic if hints.is_question || hints.is_yes => Some(":/question.svg"),
        Icon::Automatic if hints.is_ok && hints.has_choice => Some(":/question.svg"),
        Icon::Automatic if hints.is_ok => Some(":/info.svg"),
        Icon::Automatic => None,
    }
}

/// The space between the parts.
fn space(screen: Screen) -> f64 {
    f64::from(screen.width) * 0.01
}

/// Whether the buttons go one under the other. `width`: the one of all of them.
pub fn is_stacked(screen: Screen, width: f32) -> bool {
    f64::from(width) > f64::from(screen.width) - 4.0 * space(screen)
}

/// The width of the window, for a text on one line.
pub fn width(screen: Screen, parts: &Parts, has_picture: bool) -> f32 {
    let [text, buttons] = [parts.text[0], parts.buttons[0]];
    let most = (screen.width as f32 * 0.6).max(buttons);
    if text >= most || buttons >= most {
        return most;
    }
    let mut width = f64::from(buttons).max(f64::from(text) + 3.0 * space(screen)) as f32;
    if has_picture {
        width = (f64::from(width) + (f64::from(parts.picture) + 2.0 * space(screen))) as f32;
    }
    width.max(screen.width as f32 * 0.3)
}

/// The size of the window, once the text is as wide as it can. `line`: the least height for the text.
/// Nothing if it needs the whole screen.
pub fn size(screen: Screen, parts: &Parts, width: f32, line: f32) -> Option<Pair> {
    let height = line.max(parts.text[1] * 1.225) + parts.buttons[1];
    let is_whole = height > screen.height as f32;
    (!is_whole).then(|| [(f64::from(width) + space(screen) * 2.0) as f32, height])
}

/// The width of the text in a window that takes the whole screen.
pub fn whole_text(screen: Screen, picture: f32) -> f32 {
    (f64::from(screen.width as f32 - picture) - 4.0 * space(screen)) as f32
}

/// The part of the window for the picture.
pub fn picture_part(screen: Screen, picture: f32, window: f32, is_small: bool) -> f32 {
    let spaces = if is_small { 5.0 } else { 2.0 };
    ((f64::from(picture) + spaces * space(screen)) / f64::from(window)) as f32
}

/// The width of the text in the window.
pub fn text_width(screen: Screen, window: f32) -> f32 {
    (f64::from(window) - space(screen) * 2.0) as f32
}

#[cfg(test)]
mod tests {
    use super::*;

    const SCREEN: Screen = Screen {
        width: 1000,
        height: 600,
    };

    #[test]
    fn going_back() {
        let back = |refuses: &[bool]| MessageWindow::new(refuses).back;
        assert_eq!(back(&[false]), 0);
        assert_eq!(back(&[false, true, false]), 1);
        assert_eq!(back(&[false, false, false]), 2);

        let window = MessageWindow::new(&[false, true]);
        let known = Press {
            is_keyboard: true,
            is_configured: true,
            is_down: true,
            is_plain_key: true,
            is_button: true,
            is_back: false,
        };
        let unknown = Press {
            is_configured: false,
            ..known
        };
        assert_eq!(window.button(known), None);
        assert_eq!(window.button(unknown), Some(1));
        let go_back = Press {
            is_back: true,
            ..known
        };
        assert_eq!(window.button(go_back), Some(1));
        let released = Press {
            is_down: false,
            ..go_back
        };
        assert_eq!(window.button(released), None);
    }

    #[test]
    fn pictures() {
        let ok = Hints {
            is_ok: true,
            ..Hints::default()
        };
        assert_eq!(picture(Icon::Automatic, ok), Some(":/info.svg"));
        assert_eq!(
            picture(
                Icon::Automatic,
                Hints {
                    has_choice: true,
                    ..ok
                }
            ),
            Some(":/question.svg")
        );
        assert_eq!(
            picture(
                Icon::Automatic,
                Hints {
                    is_question: true,
                    ..ok
                }
            ),
            Some(":/question.svg")
        );
        assert_eq!(picture(Icon::Automatic, Hints::default()), None);
        assert_eq!(picture(Icon::Error, ok), Some(":/alert.svg"));
    }

    #[test]
    fn sizes() {
        let parts = Parts {
            text: [400.0, 100.0],
            buttons: [200.0, 50.0],
            picture: 0.0,
        };
        assert_eq!(width(SCREEN, &parts, false), 430.0);
        assert_eq!(
            width(
                SCREEN,
                &Parts {
                    picture: 30.0,
                    ..parts
                },
                true
            ),
            480.0
        );
        assert_eq!(
            width(
                SCREEN,
                &Parts {
                    text: [10.0, 0.0],
                    ..parts
                },
                false
            ),
            300.0
        );
        assert_eq!(
            width(
                SCREEN,
                &Parts {
                    text: [900.0, 0.0],
                    ..parts
                },
                false
            ),
            600.0
        );
        assert_eq!(
            width(
                SCREEN,
                &Parts {
                    buttons: [800.0, 0.0],
                    ..parts
                },
                false
            ),
            800.0
        );

        assert_eq!(size(SCREEN, &parts, 430.0, 20.0), Some([450.0, 172.5]));
        assert_eq!(
            size(
                SCREEN,
                &Parts {
                    text: [400.0, 500.0],
                    ..parts
                },
                430.0,
                20.0
            ),
            None
        );
        assert_eq!(whole_text(SCREEN, 60.0), 900.0);
        assert_eq!(
            (is_stacked(SCREEN, 960.0), is_stacked(SCREEN, 961.0)),
            (false, true)
        );
        assert_eq!(
            (
                picture_part(SCREEN, 30.0, 500.0, false),
                text_width(SCREEN, 500.0)
            ),
            (0.1, 480.0)
        );
    }
}
