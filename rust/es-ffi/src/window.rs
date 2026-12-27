//! The window of ES.

use crate::list::List;
use crate::text::{sink, Append, Text};
use es_utils::window::{self, Frames, Prompt, Screensaver, Shortcut};
use std::ffi::c_void;

/// Whether the input of a pad is left out because only the first player can use the menus. `first` is -1 without one.
#[no_mangle]
pub extern "C" fn es_is_other_player(device: i32, first: i32) -> bool {
    window::is_other_player(device, (first >= 0).then_some(first))
}

/// What a shortcut of the keyboard does.
#[no_mangle]
pub extern "C" fn es_window_shortcut(
    key: i32,
    is_down: bool,
    has_alt: bool,
    has_control: bool,
) -> Shortcut {
    window::shortcut(key, is_down, has_alt, has_control)
}

/// `EsHelpPrompt` of `es_rust_window.h`.
#[repr(C)]
pub struct HelpPrompt {
    button: Text,
    action: Text,
}

/// Gives the help to show, in its order.
///
/// # Safety
/// The list and the texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_window_help(
    prompts: List<HelpPrompt>,
    ok: Text,
    back: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, place: usize, button: Text),
) {
    // SAFETY: guaranteed by the caller
    let (prompts, ok, back) = unsafe { (prompts.get(), ok.get(), back.get()) };
    // SAFETY: guaranteed by the caller
    let prompts = prompts.iter().map(|prompt| unsafe {
        Prompt {
            button: prompt.button.get(),
            action: prompt.action.get(),
        }
    });
    for (place, button) in window::help(&prompts.collect::<Vec<_>>(), ok, back) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, place, button.into()) };
    }
}

/// The picture of a button in the help, or an empty text.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_help_picture(button: Text) -> Text {
    // SAFETY: guaranteed by the caller
    let picture = window::help_picture(unsafe { button.get() });
    picture.unwrap_or_default().as_bytes().into()
}

/// The start of the text of the help, for a narrow screen.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_help_short(text: Text) -> Text {
    // SAFETY: guaranteed by the caller
    window::short_help(unsafe { text.get() }).into()
}

/// There is a new frame. Returns whether they were counted: `counted` is then written.
#[no_mangle]
pub extern "C" fn es_frames_add(frames: &mut Frames, time: i32, counted: &mut Frames) -> bool {
    let now = frames.add(time);
    if let Some(now) = now {
        *counted = now;
    }
    now.is_some()
}

/// Gives the speed, for the user.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_frames_speed(frames: &Frames, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(frames.speed().as_bytes());
}

/// Returns whether the pointer of the mouse disappears.
#[no_mangle]
pub extern "C" fn es_pointer_wait(shown: &mut i32, time: i32) -> bool {
    window::pointer_wait(shown, time)
}

/// The picture of the battery, one of the 6 of `pictures`.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_battery_picture(
    level: i32,
    is_charging: bool,
    pictures: &[Text; 6],
) -> Text {
    // SAFETY: guaranteed by the caller
    let pictures = pictures.map(|picture| unsafe { picture.get() });
    window::battery_picture(level, is_charging, &pictures).into()
}

/// How long nothing moves before ES waits for an event, or -1.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_power_mode(name: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    window::power_mode(unsafe { name.get() })
}

/// `EsScreensaverTimes` of `es_rust_window.h`.
#[repr(C)]
pub struct ScreensaverTimes {
    behavior: Text,
    time: i32,
    video_time: i32,
    image_time: i32,
}

/// `EsPowerTimeouts` of `es_rust_window.h`.
#[repr(C)]
pub struct PowerTimeouts {
    start: i32,
    next: i32,
}

/// How long ES can wait before the screensaver starts, and while it is there.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_power_timeouts(mode: i32, times: &ScreensaverTimes) -> PowerTimeouts {
    let screensaver = Screensaver {
        // SAFETY: guaranteed by the caller
        behavior: unsafe { times.behavior.get() },
        time: times.time,
        video_time: times.video_time,
        image_time: times.image_time,
    };
    let (start, next) = window::power_timeouts(mode, &screensaver);
    PowerTimeouts { start, next }
}
