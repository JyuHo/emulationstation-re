//! The window of a message.

use crate::component_tree::Node;
use crate::list::List;
use crate::text::Text;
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
pub extern "C" fn es_message_picture(icon: Icon, hints: Hints) -> Text {
    let picture = msg_box::picture(icon, hints).unwrap_or_default();
    picture.as_bytes().into()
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
