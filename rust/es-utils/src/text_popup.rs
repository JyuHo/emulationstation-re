//! The text input popup and its keyboard on the screen: the place of the window and of its keys, and what the
//! control keys of a pad do. C++ keeps the widgets, the SDL keyboard and the drawing.

use crate::component::Pair;
use crate::menu_layout::Screen;

/// The width of the popup as a part of the screen.
const WIDTH: f32 = 0.5;
/// The height of the text when it can have several lines, in lines.
const MULTI_LINE_LINES: f32 = 6.0;
/// What the popup leaves to the left and right of its text, and below its parts.
const MARGIN: f32 = 40.0;
/// The padding of the keyboard, both parts of its screen width.
const OSK_PADDING_X: f32 = 0.02;
const OSK_PADDING_Y: f32 = 0.01;

/// The height of the text, the size of the window and where it is centered.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct PopupLayout {
    pub text_height: f32,
    pub size: Pair,
    pub position: Pair,
}

pub fn popup_layout(
    screen: Screen,
    title_height: f32,
    line_height: f32,
    buttons_height: f32,
    is_multi_line: bool,
) -> PopupLayout {
    let mut text_height = line_height;
    if is_multi_line {
        text_height *= MULTI_LINE_LINES;
    }
    let size = [
        screen.width as f32 * WIDTH,
        title_height + text_height + buttons_height + MARGIN,
    ];
    PopupLayout {
        text_height,
        size,
        position: center(screen, size),
    }
}

/// Where a component is centered on the screen.
pub fn center(screen: Screen, size: Pair) -> Pair {
    [
        (screen.width as f32 - size[0]) / 2.0,
        (screen.height as f32 - size[1]) / 2.0,
    ]
}

/// The width of the text and the part of the height of the rows of the title and of the buttons.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct PopupResize {
    pub text_width: f32,
    pub title_row: f32,
    pub buttons_row: f32,
}

pub fn popup_resize(
    width: f32,
    height: f32,
    title_height: f32,
    buttons_height: f32,
) -> PopupResize {
    PopupResize {
        text_width: width - MARGIN,
        title_row: title_height / height,
        buttons_row: buttons_height / height,
    }
}

/// Whether the back button closes the text popup. `value` is the one of the input.
pub fn closes_on_back(is_back: bool, value: i32) -> bool {
    is_back && value != 0
}

/// The padding of the keyboard, the width of its text field and the heights of its first rows.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct OskLayout {
    pub padding_x: f32,
    pub padding_y: f32,
    pub text_width: f32,
    pub title_row: f32,
    pub text_row: f32,
}

pub fn osk_padding(screen_width: i32) -> Pair {
    let width = screen_width as f32;
    [width * OSK_PADDING_X, width * OSK_PADDING_Y]
}

pub fn osk_layout(screen_width: i32, width: f32, title_height: f32, text_height: f32) -> OskLayout {
    let [padding_x, padding_y] = osk_padding(screen_width);
    OskLayout {
        padding_x,
        padding_y,
        text_width: width - (2.0 * padding_x),
        title_row: title_height + padding_y,
        text_row: text_height + 2.0 * padding_y,
    }
}

/// The size and the place of the grid of the keys.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct OskKeyboard {
    pub width: f32,
    pub height: f32,
    pub x: f32,
    pub y: f32,
}

pub fn osk_keyboard(
    screen_width: i32,
    width: f32,
    keyboard_height: f32,
    keyboard_y: f32,
) -> OskKeyboard {
    let [padding_x, padding_y] = osk_padding(screen_width);
    OskKeyboard {
        width: width - padding_x - padding_x,
        height: keyboard_height - padding_y,
        x: padding_x,
        y: keyboard_y,
    }
}

/// What the player does on the keyboard popup, besides what the keys of the grid do.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct KeyboardInput {
    pub is_keyboard: bool,
    pub is_escape: bool,
    pub value: i32,
    pub is_start: bool,
    pub is_back: bool,
    pub is_page_up: bool,
    pub is_page_down: bool,
    pub is_y: bool,
    pub is_x: bool,
    pub has_ok: bool,
}

/// What the control keys ask. `accepts` is the OK callback with the text, `resets` the OK callback with an empty
/// text, `deletes` and `spaces` write into the field, and `shifts` changes the labels of the keys.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct KeyboardAction {
    pub is_used: bool,
    pub accepts: bool,
    pub resets: bool,
    pub deletes: bool,
    pub spaces: bool,
    pub shifts: bool,
}

pub fn keyboard_input(press: KeyboardInput) -> KeyboardAction {
    let is_pressed = press.value != 0;
    if press.is_start && is_pressed {
        return KeyboardAction {
            is_used: true,
            accepts: press.has_ok,
            ..KeyboardAction::default()
        };
    }
    if press.is_keyboard && press.is_escape {
        return KeyboardAction {
            is_used: true,
            ..KeyboardAction::default()
        };
    }
    if press.is_back && is_pressed {
        return KeyboardAction {
            is_used: true,
            ..KeyboardAction::default()
        };
    }
    let resets = press.is_x && is_pressed && press.has_ok;
    KeyboardAction {
        is_used: resets,
        accepts: false,
        resets,
        deletes: press.is_page_up && is_pressed,
        spaces: press.is_page_down && is_pressed,
        shifts: press.is_y && is_pressed,
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Target {
    None,
    Text,
    Keyboard,
    KeyboardCursor,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct NavPress {
    pub is_down: bool,
    pub is_up: bool,
    pub is_left: bool,
    pub is_right: bool,
    pub is_keyboard_selected: bool,
    pub cursor_x: i32,
    pub cursor_y: i32,
    pub columns: i32,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Navigation {
    pub target: Target,
    pub cursor: [i32; 2],
}

/// What an unhandled direction does in the grid of the popup.
pub fn navigate(press: NavPress) -> Navigation {
    let target = if press.is_down {
        Target::Text
    } else if press.is_up {
        Target::Keyboard
    } else if !press.is_keyboard_selected {
        Target::None
    } else if press.is_left || press.is_right {
        Target::KeyboardCursor
    } else {
        Target::None
    };
    let cursor = match target {
        Target::KeyboardCursor if press.is_left => [press.columns - 1, press.cursor_y],
        Target::KeyboardCursor => [0, press.cursor_y],
        _ => [press.cursor_x, press.cursor_y],
    };
    Navigation { target, cursor }
}

/// Where the popup ends and whether it appears by moving to its place.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Finish {
    pub position: Pair,
    pub animates: bool,
}

pub fn finish(screen: Screen, size: Pair, is_multi_line: bool) -> Finish {
    Finish {
        position: center(screen, size),
        animates: !is_multi_line,
    }
}

/// The prompts that a popup adds to those of its grid, in their order.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum HelpPrompt {
    Back,
    Reset,
    Shift,
    Ok,
    Space,
    Delete,
}

pub fn help_prompts(is_keyboard: bool, has_ok: bool) -> Vec<HelpPrompt> {
    if !is_keyboard {
        return vec![HelpPrompt::Back];
    }
    let mut prompts = Vec::with_capacity(6);
    if has_ok {
        prompts.push(HelpPrompt::Reset);
    }
    prompts.extend([
        HelpPrompt::Shift,
        HelpPrompt::Ok,
        HelpPrompt::Back,
        HelpPrompt::Space,
        HelpPrompt::Delete,
    ]);
    prompts
}

#[cfg(test)]
mod tests {
    use super::*;

    const SCREEN: Screen = Screen {
        width: 1000,
        height: 600,
    };

    #[test]
    fn popup_layout_places_the_window() {
        let one = popup_layout(SCREEN, 20.0, 10.0, 50.0, false);
        assert_eq!(one.text_height, 10.0);
        assert_eq!(one.size, [500.0, 120.0]);
        assert_eq!(one.position, [250.0, 240.0]);

        let several = popup_layout(SCREEN, 20.0, 10.0, 50.0, true);
        assert_eq!(several.text_height, 60.0);
        assert_eq!(several.size, [500.0, 170.0]);
        assert_eq!(several.position, [250.0, 215.0]);
    }

    #[test]
    fn popup_resize_keeps_the_margins() {
        let resize = popup_resize(500.0, 170.0, 20.0, 50.0);
        assert_eq!(
            resize,
            PopupResize {
                text_width: 460.0,
                title_row: 20.0 / 170.0,
                buttons_row: 50.0 / 170.0,
            }
        );
        assert_eq!(popup_resize(500.0, 0.0, 0.0, 0.0).text_width, 460.0);
        assert!(popup_resize(500.0, 0.0, 20.0, 0.0).title_row.is_infinite());
    }

    #[test]
    fn back_closes_on_any_nonzero_value() {
        assert!(closes_on_back(true, 1));
        assert!(closes_on_back(true, -1));
        assert!(closes_on_back(true, i32::MIN));
        assert!(!closes_on_back(true, 0));
        assert!(!closes_on_back(false, 1));
    }

    #[test]
    fn osk_layout_uses_the_screen_width() {
        let layout = osk_layout(1000, 800.0, 30.0, 80.0);
        assert_eq!(layout.padding_x, 20.0);
        assert_eq!(layout.padding_y, 10.0);
        assert_eq!(layout.text_width, 760.0);
        assert_eq!(layout.title_row, 40.0);
        assert_eq!(layout.text_row, 100.0);

        let keyboard = osk_keyboard(1000, 800.0, 200.0, 50.0);
        assert_eq!(
            keyboard,
            OskKeyboard {
                width: 760.0,
                height: 190.0,
                x: 20.0,
                y: 50.0,
            }
        );
        let small = osk_layout(0, 800.0, 30.0, 80.0);
        assert_eq!((small.padding_x, small.padding_y), (0.0, 0.0));
        assert_eq!((small.text_width, small.text_row), (800.0, 80.0));
    }

    fn press() -> KeyboardInput {
        KeyboardInput::default()
    }

    #[test]
    fn control_keys_of_the_keyboard() {
        let start = KeyboardInput {
            is_start: true,
            has_ok: true,
            value: 1,
            ..press()
        };
        let action = keyboard_input(start);
        assert!(action.is_used && action.accepts && !action.resets);

        let action = keyboard_input(KeyboardInput {
            has_ok: false,
            ..start
        });
        assert!(action.is_used && !action.accepts);

        // A release of start falls through to the other keys.
        let action = keyboard_input(KeyboardInput {
            is_start: true,
            is_back: true,
            value: 0,
            ..press()
        });
        assert!(!action.is_used && !action.accepts);

        // Escape closes even when the key is released.
        for value in [0, 1, -1] {
            let action = keyboard_input(KeyboardInput {
                is_keyboard: true,
                is_escape: true,
                value,
                is_back: true,
                ..press()
            });
            assert!(action.is_used && !action.accepts && !action.deletes);
        }
        let action = keyboard_input(KeyboardInput {
            is_keyboard: false,
            is_escape: true,
            value: 1,
            ..press()
        });
        assert!(!action.is_used);

        // Back uses the truth of the value, like the integer of the input.
        for value in [1, -1, i32::MIN, i32::MAX] {
            let action = keyboard_input(KeyboardInput {
                is_back: true,
                value,
                ..press()
            });
            assert!(action.is_used);
        }

        // The other keys only act when pressed, and do not consume the input.
        let action = keyboard_input(KeyboardInput {
            is_page_up: true,
            is_page_down: true,
            is_y: true,
            is_x: true,
            has_ok: true,
            value: 1,
            ..press()
        });
        assert_eq!(
            action,
            KeyboardAction {
                is_used: true,
                accepts: false,
                resets: true,
                deletes: true,
                spaces: true,
                shifts: true,
            }
        );

        let action = keyboard_input(KeyboardInput {
            is_page_up: true,
            is_page_down: true,
            is_y: true,
            is_x: true,
            has_ok: false,
            value: -5,
            ..press()
        });
        assert_eq!(
            action,
            KeyboardAction {
                is_used: false,
                accepts: false,
                resets: false,
                deletes: true,
                spaces: true,
                shifts: true,
            }
        );

        let action = keyboard_input(KeyboardInput {
            is_page_up: true,
            is_page_down: true,
            is_y: true,
            is_x: true,
            has_ok: true,
            value: 0,
            ..press()
        });
        assert_eq!(action, KeyboardAction::default());
    }

    fn nav(
        is_down: bool,
        is_up: bool,
        is_left: bool,
        is_right: bool,
        is_keyboard_selected: bool,
    ) -> NavPress {
        NavPress {
            is_down,
            is_up,
            is_left,
            is_right,
            is_keyboard_selected,
            cursor_x: 4,
            cursor_y: 2,
            columns: 13,
        }
    }

    #[test]
    fn navigation_in_the_grid() {
        let navigation = navigate(nav(true, true, true, true, false));
        assert_eq!(navigation.target, Target::Text);
        assert_eq!(navigation.cursor, [4, 2]);

        let navigation = navigate(nav(false, true, true, true, false));
        assert_eq!(navigation.target, Target::Keyboard);
        assert_eq!(navigation.cursor, [4, 2]);

        let navigation = navigate(nav(false, false, true, true, false));
        assert_eq!(navigation.target, Target::None);
        assert_eq!(navigation.cursor, [4, 2]);

        let navigation = navigate(nav(false, false, true, true, true));
        assert_eq!(navigation.target, Target::KeyboardCursor);
        assert_eq!(navigation.cursor, [12, 2]);

        let navigation = navigate(nav(false, false, false, true, true));
        assert_eq!(navigation.target, Target::KeyboardCursor);
        assert_eq!(navigation.cursor, [0, 2]);

        let navigation = navigate(nav(false, false, false, false, true));
        assert_eq!(navigation.target, Target::None);
        assert_eq!(navigation.cursor, [4, 2]);

        let mut edge = nav(false, false, true, false, true);
        edge.columns = 1;
        edge.cursor_y = -3;
        let navigation = navigate(edge);
        assert_eq!(navigation.target, Target::KeyboardCursor);
        assert_eq!(navigation.cursor, [0, -3]);
    }

    #[test]
    fn finish_centers_and_animates_one_line_only() {
        let one = finish(SCREEN, [500.0, 300.0], false);
        assert_eq!(one.position, [250.0, 150.0]);
        assert!(one.animates);
        let several = finish(SCREEN, [500.0, 300.0], true);
        assert_eq!(several.position, [250.0, 150.0]);
        assert!(!several.animates);
        assert_eq!(center(SCREEN, [200.0, 100.0]), [400.0, 250.0]);
    }

    #[test]
    fn prompts_of_the_popups() {
        assert_eq!(help_prompts(false, false), [HelpPrompt::Back]);
        assert_eq!(help_prompts(false, true), [HelpPrompt::Back]);
        assert_eq!(
            help_prompts(true, true),
            [
                HelpPrompt::Reset,
                HelpPrompt::Shift,
                HelpPrompt::Ok,
                HelpPrompt::Back,
                HelpPrompt::Space,
                HelpPrompt::Delete,
            ]
        );
        assert_eq!(
            help_prompts(true, false),
            [
                HelpPrompt::Shift,
                HelpPrompt::Ok,
                HelpPrompt::Back,
                HelpPrompt::Space,
                HelpPrompt::Delete,
            ]
        );
    }
}
