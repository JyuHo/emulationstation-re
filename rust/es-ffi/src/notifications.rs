//! The notifications of the window.

use crate::list::List;
use es_utils::notifications::{self, Look, Message, Progress, ProgressBox, ProgressPlace, Volume};

/// How long a message stays, in milliseconds.
#[no_mangle]
pub extern "C" fn es_message_duration(wanted: i32, seconds: i32) -> i32 {
    notifications::duration(wanted, seconds)
}

/// How a message is drawn, `elapsed` milliseconds after it appeared.
#[no_mangle]
pub extern "C" fn es_message_look(elapsed: i32, duration: i32) -> Look {
    notifications::message(elapsed, duration)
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
