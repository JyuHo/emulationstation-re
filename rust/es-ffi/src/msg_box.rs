//! The window of a message.

use crate::component_tree::Node;
use crate::list::List;
use crate::text::{ByValue, Text};
use es_utils::menu_layout::Screen;
use es_utils::msg_box::{self, Hints, Icon, MessageWindow, Parts, Press};

/// Makes the window of a message of a component. `refuses`: for each button, whether it is "ok" or "no".
///
/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_message_init(node: &mut Node, refuses: List<bool>) {
    // SAFETY: guaranteed by the caller
    let window = MessageWindow::new(unsafe { refuses.get() });
    node.widget = Some(Box::new(window));
}

/// The number of the button that is pressed by this, or -1.
#[no_mangle]
pub extern "C" fn es_message_button(node: &mut Node, press: Press) -> i32 {
    let button = node.widget::<MessageWindow>().0.button(press);
    button.map_or(-1, |button| button as i32)
}

/// The picture of the message, or an empty text.
#[no_mangle]
pub extern "C" fn es_message_picture(ByValue(icon): ByValue<Icon>, hints: Hints) -> Text {
    let picture = msg_box::picture(icon, hints).unwrap_or_default();
    picture.as_bytes().into()
}

/// The hints of a message. `yes_label` and `ok_label` are translated by C++.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_message_hints(
    text: Text,
    first_button: Text,
    yes_label: Text,
    ok_label: Text,
    has_choice: bool,
) -> Hints {
    // SAFETY: guaranteed by the caller
    let (text, first_button, yes_label, ok_label) = unsafe {
        (
            text.get(),
            first_button.get(),
            yes_label.get(),
            ok_label.get(),
        )
    };
    msg_box::hints(text, first_button, yes_label, ok_label, has_choice)
}

/// The largest size of the picture, twice the height of the letters of the text.
#[no_mangle]
pub extern "C" fn es_message_picture_size(letter_height: f32) -> f32 {
    msg_box::picture_size(letter_height)
}

/// The margin on each side of the text: 1.5 % of the width of the screen.
#[no_mangle]
pub extern "C" fn es_message_text_margin(screen_width: i32) -> f32 {
    msg_box::text_margin(screen_width)
}

/// Where the picture and the text go in the grid, and the alignment of the text.
#[no_mangle]
pub extern "C" fn es_message_layout(
    has_picture: bool,
    is_small_screen: bool,
    is_rtl: bool,
) -> msg_box::Layout {
    msg_box::layout(has_picture, is_small_screen, is_rtl)
}

/// The column of the picture in the grid.
#[no_mangle]
pub extern "C" fn es_message_picture_column(is_rtl: bool) -> i32 {
    msg_box::picture_column(is_rtl)
}

/// Whether the label of a button is one that closes the message.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_message_is_refusing(
    label: Text,
    ok_label: Text,
    no_label: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (label, ok_label, no_label) = unsafe { (label.get(), ok_label.get(), no_label.get()) };
    msg_box::is_refusing(label, ok_label, no_label)
}

#[no_mangle]
pub extern "C" fn es_message_is_stacked(screen: Screen, width: f32) -> bool {
    msg_box::is_stacked(screen, width)
}

#[no_mangle]
pub extern "C" fn es_message_width(screen: Screen, parts: &Parts, has_picture: bool) -> f32 {
    msg_box::width(screen, parts, has_picture)
}

/// Writes the size of the window. False if it needs the whole screen.
#[no_mangle]
pub extern "C" fn es_message_size(
    screen: Screen,
    parts: &Parts,
    width: f32,
    line: f32,
    size: &mut [f32; 2],
) -> bool {
    let found = msg_box::size(screen, parts, width, line);
    *size = found.unwrap_or([screen.width as f32, screen.height as f32]);
    found.is_some()
}

#[no_mangle]
pub extern "C" fn es_message_whole_text(screen: Screen, picture: f32) -> f32 {
    msg_box::whole_text(screen, picture)
}

#[no_mangle]
pub extern "C" fn es_message_picture_part(
    screen: Screen,
    picture: f32,
    window: f32,
    is_small: bool,
) -> f32 {
    msg_box::picture_part(screen, picture, window, is_small)
}

#[no_mangle]
pub extern "C" fn es_message_text_width(screen: Screen, window: f32) -> f32 {
    msg_box::text_width(screen, window)
}
