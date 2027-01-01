//! The dialog that detects a controller: its texts, the held button that starts the configuration, and the hold timer.

use crate::case;

/// The time a button is held before the configuration of its device starts, in milliseconds.
pub const HOLD_TIME: i32 = 1000;

/// The size of the dialog: the whole screen, or 60 % by 50 % of it.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct DialogSize {
    pub width: f32,
    pub height: f32,
}

pub fn dialog_size(full_screen: bool, screen_width: i32, screen_height: i32) -> DialogSize {
    let (width, height) = (screen_width as f32, screen_height as f32);
    if full_screen {
        DialogSize { width, height }
    } else {
        DialogSize {
            width: width * 0.6,
            height: height * 0.5,
        }
    }
}

/// The heights of the rows of the dialog that depend on the height of their fonts.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct DialogRows {
    pub title: f32,
    pub message1: f32,
    pub message2: f32,
}

pub fn dialog_rows(title: f32, message1: f32, message2: f32) -> DialogRows {
    DialogRows {
        title: title * 1.1,
        message1,
        message2,
    }
}

const DEVICE_KEYBOARD: i32 = -1;
const DEVICE_MOUSE: i32 = -3;
const TYPE_BUTTON: i32 = 1;
const TYPE_KEY: i32 = 3;
const TYPE_CEC_BUTTON: i32 = 4;
/// `SDLK_ESCAPE` of SDL3.
const KEY_ESCAPE: i32 = 0x1b;

/// A text that the caller says, in its own language.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Message {
    Welcome,
    ConfigureInput,
    NoGamepads,
    /// `ngettext("%i GAMEPAD DETECTED", "%i GAMEPADS DETECTED", count)`.
    GamepadCount(i32),
    HoldButton,
    PressEscape,
    PressEscapeOrHotkey,
}

/// The title of the dialog, which depends on whether it is the first run.
pub fn title(first_run: bool, say: &mut impl FnMut(Message) -> Vec<u8>) -> Vec<u8> {
    say(if first_run {
        Message::Welcome
    } else {
        Message::ConfigureInput
    })
}

/// The number of gamepads that were detected, or that there is none.
pub fn device_info(num_gamepads: i32, say: &mut impl FnMut(Message) -> Vec<u8>) -> Vec<u8> {
    if num_gamepads > 0 {
        say(Message::GamepadCount(num_gamepads))
    } else {
        say(Message::NoGamepads)
    }
}

pub fn hold_message(say: &mut impl FnMut(Message) -> Vec<u8>) -> Vec<u8> {
    say(Message::HoldButton)
}

pub fn cancel_message(first_run: bool, say: &mut impl FnMut(Message) -> Vec<u8>) -> Vec<u8> {
    say(if first_run {
        Message::PressEscape
    } else {
        Message::PressEscapeOrHotkey
    })
}

/// An input of the pad or of the keyboard.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub struct Input {
    pub device: i32,
    /// `InputType` of C++.
    pub kind: i32,
    pub id: i32,
    pub value: i32,
}

/// What an input did. Mouse movements are consumed without doing anything.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct InputResult {
    pub handled: bool,
    /// The dialog closes without configuring a device.
    pub canceled: bool,
    /// The text of the held device changed, and is now [`DetectDevice::held_text`].
    pub text_changed: bool,
}

/// What one frame of the dialog did.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub struct Update {
    /// A device is held.
    pub holding: bool,
    /// On the first run, a known device and its configuration let the dialog finish at once.
    pub early_done: bool,
    /// The hold is complete: the configuration opens for `config`.
    pub start_config: bool,
    /// The new color of the held device text, when it changes.
    pub color: Option<u32>,
    pub config: Option<u64>,
}

/// The state of the dialog. `config` is an opaque identifier of the C++ `InputConfig`.
pub struct DetectDevice {
    first_run: bool,
    held_config: Option<u64>,
    hold_time: i32,
    held_text: Vec<u8>,
}

fn upper(text: &[u8]) -> Vec<u8> {
    let mut text = text.to_vec();
    let length = case::make_upper(&mut text);
    text.truncate(length);
    text
}

impl DetectDevice {
    pub fn new(first_run: bool) -> Self {
        Self {
            first_run,
            held_config: None,
            hold_time: 0,
            held_text: Vec::new(),
        }
    }

    pub fn first_run(&self) -> bool {
        self.first_run
    }

    pub fn is_holding(&self) -> bool {
        self.held_config.is_some()
    }

    pub fn held_text(&self) -> &[u8] {
        &self.held_text
    }

    /// Handles an input. `is_hotkey`: whether the hotkey of the device is mapped to it.
    pub fn input(
        &mut self,
        config: u64,
        device_name: &[u8],
        input: Input,
        is_hotkey: bool,
    ) -> InputResult {
        let mut result = InputResult {
            handled: true,
            canceled: false,
            text_changed: false,
        };

        if input.device == DEVICE_MOUSE {
            return result;
        }

        if (!self.first_run
            && input.device == DEVICE_KEYBOARD
            && input.kind == TYPE_KEY
            && input.value != 0
            && input.id == KEY_ESCAPE)
            || (input.device != DEVICE_KEYBOARD && is_hotkey)
        {
            result.canceled = true;
            return result;
        }

        if matches!(input.kind, TYPE_BUTTON | TYPE_KEY | TYPE_CEC_BUTTON) {
            if input.value != 0 && self.held_config.is_none() {
                self.held_config = Some(config);
                self.hold_time = HOLD_TIME;
                self.held_text = upper(device_name);
                result.text_changed = true;
            } else if input.value == 0 && self.held_config == Some(config) {
                self.held_config = None;
                self.held_text.clear();
                result.text_changed = true;
            }
        }

        result
    }

    /// Advances the hold timer. `config_exists`: the configuration file of the inputs exists.
    /// `configured_devices`: the number of devices that have a mapping in it.
    pub fn update(&mut self, delta: i32, config_exists: bool, configured_devices: i32) -> Update {
        let Some(config) = self.held_config else {
            return Update::default();
        };

        if self.first_run && config_exists && configured_devices > 0 {
            return Update {
                holding: true,
                early_done: true,
                config: Some(config),
                ..Update::default()
            };
        }

        self.hold_time = self.hold_time.wrapping_sub(delta);
        let progress = self.hold_time as f32 / HOLD_TIME as f32;
        // A C++ cast from a float to unsigned char truncates, then keeps the low byte.
        let shade = ((progress * 255.0) as i64) as u8;
        let color =
            (u32::from(shade) << 24) | (u32::from(shade) << 16) | (u32::from(shade) << 8) | 0xFF;
        Update {
            holding: true,
            early_done: false,
            start_config: self.hold_time <= 0,
            color: Some(color),
            config: Some(config),
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn say(message: Message) -> Vec<u8> {
        match message {
            Message::Welcome => b"WELCOME".to_vec(),
            Message::ConfigureInput => b"CONFIGURE INPUT".to_vec(),
            Message::NoGamepads => b"NO GAMEPADS DETECTED".to_vec(),
            Message::GamepadCount(count) => format!("{count} GAMEPAD(S) DETECTED").into_bytes(),
            Message::HoldButton => b"HOLD A BUTTON".to_vec(),
            Message::PressEscape => b"PRESS ESC".to_vec(),
            Message::PressEscapeOrHotkey => b"PRESS ESC OR A HOTKEY".to_vec(),
        }
    }

    fn button(device: i32, id: i32, value: i32) -> Input {
        Input {
            device,
            kind: TYPE_BUTTON,
            id,
            value,
        }
    }

    #[test]
    fn texts() {
        let mut reply = Vec::new();
        let mut collect = |message| {
            reply.push(message);
            say(message)
        };
        assert_eq!(title(true, &mut collect), b"WELCOME");
        assert_eq!(title(false, &mut collect), b"CONFIGURE INPUT");
        assert_eq!(device_info(0, &mut collect), b"NO GAMEPADS DETECTED");
        assert_eq!(device_info(-3, &mut collect), b"NO GAMEPADS DETECTED");
        assert_eq!(device_info(1, &mut collect), b"1 GAMEPAD(S) DETECTED");
        assert_eq!(device_info(4, &mut collect), b"4 GAMEPAD(S) DETECTED");
        assert_eq!(hold_message(&mut collect), b"HOLD A BUTTON");
        assert_eq!(cancel_message(true, &mut collect), b"PRESS ESC");
        assert_eq!(
            cancel_message(false, &mut collect),
            b"PRESS ESC OR A HOTKEY"
        );
        assert_eq!(
            reply,
            [
                Message::Welcome,
                Message::ConfigureInput,
                Message::NoGamepads,
                Message::NoGamepads,
                Message::GamepadCount(1),
                Message::GamepadCount(4),
                Message::HoldButton,
                Message::PressEscape,
                Message::PressEscapeOrHotkey,
            ]
        );
    }

    #[test]
    fn holds_and_releases() {
        let mut dialog = DetectDevice::new(true);
        // A mouse never does anything.
        assert_eq!(
            dialog.input(
                7,
                b"Pad",
                Input {
                    device: DEVICE_MOUSE,
                    kind: TYPE_BUTTON,
                    id: 1,
                    value: 1
                },
                true
            ),
            InputResult {
                handled: true,
                canceled: false,
                text_changed: false
            }
        );
        // A hat does not start a hold either.
        let hat = Input {
            device: 0,
            kind: 2,
            id: 0,
            value: 1,
        };
        assert!(!dialog.input(7, b"Pad", hat, false).text_changed);
        assert!(!dialog.is_holding());

        let down = dialog.input(7, "Pad école".as_bytes(), button(0, 2, 1), false);
        assert_eq!(
            down,
            InputResult {
                handled: true,
                canceled: false,
                text_changed: true
            }
        );
        assert!(dialog.is_holding());
        assert_eq!(dialog.held_text(), "PAD ÉCOLE".as_bytes());

        // Another press while one is held changes nothing.
        assert!(
            !dialog
                .input(9, b"Other", button(1, 3, 1), false)
                .text_changed
        );
        assert_eq!(dialog.held_text(), "PAD ÉCOLE".as_bytes());

        // Releasing another config leaves it held.
        assert!(
            !dialog
                .input(9, b"Other", button(1, 3, 0), false)
                .text_changed
        );
        assert!(dialog.is_holding());

        let up = dialog.input(7, b"Ignored", button(0, 2, 0), false);
        assert_eq!(
            up,
            InputResult {
                handled: true,
                canceled: false,
                text_changed: true
            }
        );
        assert!(!dialog.is_holding());
        assert!(dialog.held_text().is_empty());
    }

    #[test]
    fn cancels() {
        // ESC only cancels when it is not the first run.
        let escape = Input {
            device: DEVICE_KEYBOARD,
            kind: TYPE_KEY,
            id: KEY_ESCAPE,
            value: 1,
        };
        let mut first = DetectDevice::new(true);
        assert!(!first.input(1, b"Keyboard", escape, false).canceled);
        // It is a key, so it starts holding the keyboard.
        assert!(first.is_holding());
        assert_eq!(first.held_text(), b"KEYBOARD");

        let mut later = DetectDevice::new(false);
        assert!(later.input(1, b"Keyboard", escape, false).canceled);
        assert!(!later.is_holding());

        // A released ESC does not cancel.
        assert!(
            !DetectDevice::new(false)
                .input(1, b"Keyboard", Input { value: 0, ..escape }, false)
                .canceled
        );
        // Another key does not cancel.
        assert!(
            !DetectDevice::new(false)
                .input(1, b"Keyboard", Input { id: 13, ..escape }, false)
                .canceled
        );
        // A hotkey cancels every device but the keyboard, even when released.
        assert!(
            DetectDevice::new(true)
                .input(1, b"Pad", button(2, 4, 0), true)
                .canceled
        );
        assert!(
            !DetectDevice::new(true)
                .input(1, b"Keyboard", escape, true)
                .canceled
        );
        // The mouse is ignored before the cancel checks.
        assert!(
            !DetectDevice::new(false)
                .input(
                    1,
                    b"Mouse",
                    Input {
                        device: DEVICE_MOUSE,
                        kind: TYPE_KEY,
                        id: KEY_ESCAPE,
                        value: 1
                    },
                    true
                )
                .canceled
        );
    }

    #[test]
    fn timers_and_colors() {
        let mut dialog = DetectDevice::new(false);
        assert_eq!(dialog.update(16, false, 0), Update::default());

        dialog.input(3, b"Pad", button(0, 0, 1), false);
        let update = dialog.update(400, false, 0);
        assert_eq!(update.config, Some(3));
        assert!(update.holding && !update.early_done && !update.start_config);
        assert_eq!(update.color, Some(0x999999FF));

        // 600 ms are left: the color stays at its shade.
        let update = dialog.update(0, false, 0);
        assert_eq!(update.color, Some(0x999999FF));
        let update = dialog.update(600, false, 0);
        assert!(update.start_config && !update.early_done);
        assert_eq!(update.color, Some(0x000000FF));

        // On the first run, a configuration and a configured device finish at once.
        let mut first = DetectDevice::new(true);
        first.input(5, b"Pad", button(0, 0, 1), false);
        assert_eq!(
            first.update(16, false, 2),
            Update {
                holding: true,
                early_done: false,
                start_config: false,
                color: Some(0xFAFAFAFF),
                config: Some(5),
            }
        );
        assert_eq!(
            first.update(16, true, 2),
            Update {
                holding: true,
                early_done: true,
                start_config: false,
                color: None,
                config: Some(5),
            }
        );
        assert!(!first.update(16, true, 0).early_done);
        assert!(
            !DetectDevice::new(false)
                .input(1, b"Pad", button(0, 0, 1), false)
                .canceled
        );
    }

    #[test]
    fn negative_times_wrap_like_the_c_plus_plus_cast() {
        let mut dialog = DetectDevice::new(true);
        dialog.input(1, b"Pad", button(0, 0, 1), false);
        // -10 / 1000 * 255 = -2.55, truncated to -2, low byte 254.
        let update = dialog.update(1010, false, 0);
        assert!(update.start_config);
        assert_eq!(update.color, Some(0xFEFEFEFF));
    }

    #[test]
    fn dialog_geometry() {
        assert_eq!(
            dialog_size(true, 1000, 600),
            DialogSize {
                width: 1000.0,
                height: 600.0
            }
        );
        assert_eq!(
            dialog_size(false, 1000, 600),
            DialogSize {
                width: 600.0,
                height: 300.0
            }
        );
        assert_eq!(
            dialog_rows(10.0, 12.0, 8.0),
            DialogRows {
                title: 11.0,
                message1: 12.0,
                message2: 8.0,
            }
        );
    }
}
