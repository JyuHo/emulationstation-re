//! The notifications of the window.

use crate::component_tree::Node;
use crate::list::List;
use es_utils::component::Pair;
use es_utils::notifications::{
    self, Look, Message, Popup, Progress, ProgressBox, ProgressPlace, Volume,
};

/// Makes a message of a component. `text`: its size, that receives the room it gets.
#[no_mangle]
pub extern "C" fn es_popup_init(
    node: &mut Node,
    screen: &[i32; 2],
    duration: i32,
    text: &mut Pair,
    window: &mut Pair,
) {
    let popup = Popup::new(*screen, duration);
    *text = popup.text(*text);
    *window = popup.size(*text);
    node.widget = Some(Box::new(popup));
}

/// Writes where the window is.
#[no_mangle]
pub extern "C" fn es_popup_place(node: &mut Node, is_in_corner: bool, place: &mut Pair) {
    let (popup, state) = node.widget::<Popup>();
    *place = popup.place(state.place.size[0], is_in_corner);
}

/// `now`: the time in milliseconds.
#[no_mangle]
pub extern "C" fn es_popup_wait(node: &mut Node, now: i32) -> Look {
    node.widget::<Popup>().0.wait(now)
}

#[no_mangle]
pub extern "C" fn es_popup_look(node: &mut Node) -> Look {
    node.widget::<Popup>().0.look
}

/// How long a message stays, in milliseconds.
#[no_mangle]
pub extern "C" fn es_message_duration(wanted: i32, seconds: i32) -> i32 {
    notifications::duration(wanted, seconds)
}

/// Writes how high each message is.
///
/// # Safety
/// The list is valid, and `places` has a number for each message.
#[no_mangle]
pub unsafe extern "C" fn es_message_places(top: f32, messages: List<Message>, places: *mut f32) {
    // SAFETY: guaranteed by the caller
    let found = notifications::message_places(top, unsafe { messages.get() });
    // SAFETY: guaranteed by the caller, there is a place for each message
    unsafe { std::ptr::copy_nonoverlapping(found.as_ptr(), places, found.len()) };
}

/// Time goes by for the progress of a download.
#[no_mangle]
pub extern "C" fn es_progress_wait(progress: &mut Progress, time: i32) {
    progress.wait(time);
}

/// Writes where the progress of each download is.
///
/// # Safety
/// The list is valid, `screen` and `corner` have two numbers, and `places` has one place for each item.
#[no_mangle]
pub unsafe extern "C" fn es_progress_places(
    screen: &[i32; 2],
    corner: &[i32; 2],
    boxes: List<ProgressBox>,
    places: *mut ProgressPlace,
) {
    // SAFETY: guaranteed by the caller
    let found = notifications::progress_places(*screen, *corner, unsafe { boxes.get() });
    // SAFETY: guaranteed by the caller, there is a place for each item
    unsafe { std::ptr::copy_nonoverlapping(found.as_ptr(), places, found.len()) };
}

/// Returns whether the volume disappears.
#[no_mangle]
pub extern "C" fn es_volume_wait(volume: &mut Volume, time: i32) -> bool {
    volume.wait(time)
}

/// Returns whether it is time to look at the volume again.
#[no_mangle]
pub extern "C" fn es_volume_is_check_time(volume: &mut Volume, time: i32) -> bool {
    volume.is_check_time(time)
}

/// Returns whether the volume has changed and is shown.
#[no_mangle]
pub extern "C" fn es_volume_set(volume: &mut Volume, level: i32) -> bool {
    volume.set(level)
}

#[no_mangle]
pub extern "C" fn es_volume_opacity(volume: &Volume) -> i32 {
    volume.opacity()
}
