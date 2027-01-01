//! The notifications of the window: the queue of messages, the popups, the song titles and the downloads.

use crate::text::Text;
use es_utils::notifications::Look;
use es_utils::window_notifications::{Action, ActionKind, WindowNotifications};
use std::ffi::c_void;

/// `EsWindowNotificationAction` of `es_rust_window_notifications.h`.
#[repr(C)]
pub struct WindowNotificationAction {
    kind: ActionKind,
    id: usize,
    message: Text,
    duration: i32,
    corner: bool,
}

type Emit = unsafe extern "C" fn(*mut c_void, *const WindowNotificationAction);
type UpdatePopup = unsafe extern "C" fn(*mut c_void, usize, i32) -> Look;
type UpdateAsync = unsafe extern "C" fn(*mut c_void, usize, i32) -> bool;

/// Gives an action to C++. The message is only valid during the call.
///
/// # Safety
/// `context` and `emit` are valid for the call.
unsafe fn send(emit: Emit, context: *mut c_void, action: Action<'_>) {
    let action = WindowNotificationAction {
        kind: action.kind,
        id: action.id,
        message: action.text.into(),
        duration: action.duration,
        corner: action.corner,
    };
    // SAFETY: guaranteed by the caller
    unsafe { emit(context, &action) };
}

#[no_mangle]
pub extern "C" fn es_window_notifications_new() -> *mut WindowNotifications {
    Box::into_raw(Box::new(WindowNotifications::new()))
}

/// # Safety
/// `state` comes from `es_window_notifications_new`, and nothing uses it any more.
#[no_mangle]
pub unsafe extern "C" fn es_window_notifications_free(state: *mut WindowNotifications) {
    if !state.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(state) });
    }
}

/// Queues a message. A duration that is not positive falls back to `titlesSeconds`.
///
/// # Safety
/// `state` is valid and `message` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_window_notifications_queue(
    state: &mut WindowNotifications,
    message: Text,
    duration: i32,
    corner: bool,
    titles_seconds: i32,
) {
    // SAFETY: guaranteed by the caller
    state.queue(unsafe { message.get() }, duration, corner, titles_seconds);
}

/// Takes the last queued message, if any, and emits what has to be done.
///
/// # Safety
/// `state` is valid, and `emit` accepts `context` for the duration of the call.
#[no_mangle]
pub unsafe extern "C" fn es_window_notifications_process_messages(
    state: &mut WindowNotifications,
    context: *mut c_void,
    emit: Emit,
) {
    state.process_messages(&mut |action| {
        // SAFETY: guaranteed by the caller
        unsafe { send(emit, context, action) };
    });
}

/// Removes every popup, if any.
///
/// # Safety
/// `state` is valid, and `emit` accepts `context` for the duration of the call.
#[no_mangle]
pub unsafe extern "C" fn es_window_notifications_stop_popups(
    state: &mut WindowNotifications,
    context: *mut c_void,
    emit: Emit,
) {
    state.stop_popups(&mut |action| {
        // SAFETY: guaranteed by the caller
        unsafe { send(emit, context, action) };
    });
}

/// Updates each popup from the last to the first, through `update`.
///
/// # Safety
/// `state` is valid, `emit` and `update` accept `context` for the duration of the call.
#[no_mangle]
pub unsafe extern "C" fn es_window_notifications_update_popups(
    state: &mut WindowNotifications,
    context: *mut c_void,
    delta_time: i32,
    emit: Emit,
    update: UpdatePopup,
) {
    state.update_popups(
        |id| {
            // SAFETY: guaranteed by the caller
            unsafe { update(context, id, delta_time) }
        },
        &mut |action| {
            // SAFETY: guaranteed by the caller
            unsafe { send(emit, context, action) };
        },
    );
}

/// Replaces the song popups with the new song title.
///
/// # Safety
/// `state` is valid, `song_name` is valid during the call, and `emit` accepts `context` for the duration of the
/// call.
#[no_mangle]
pub unsafe extern "C" fn es_window_notifications_process_song_titles(
    state: &mut WindowNotifications,
    song_name_changed: bool,
    titles_enabled: bool,
    song_name: Text,
    titles_seconds: i32,
    context: *mut c_void,
    emit: Emit,
) {
    state.process_song_titles(
        song_name_changed,
        titles_enabled,
        // SAFETY: guaranteed by the caller
        unsafe { song_name.get() },
        titles_seconds,
        &mut |action| {
            // SAFETY: guaranteed by the caller
            unsafe { send(emit, context, action) };
        },
    );
}

/// Adds an asynchronous notification and returns its id.
///
/// # Safety
/// `state` is valid, and `emit` accepts `context` for the duration of the call.
#[no_mangle]
pub unsafe extern "C" fn es_window_notifications_add_async(
    state: &mut WindowNotifications,
    context: *mut c_void,
    emit: Emit,
) -> usize {
    state.add_async(&mut |action| {
        // SAFETY: guaranteed by the caller
        unsafe { send(emit, context, action) };
    })
}

/// Updates each asynchronous notification from the last to the first, through `update`.
///
/// # Safety
/// `state` is valid, `emit` and `update` accept `context` for the duration of the call.
#[no_mangle]
pub unsafe extern "C" fn es_window_notifications_update_async(
    state: &mut WindowNotifications,
    context: *mut c_void,
    delta_time: i32,
    emit: Emit,
    update: UpdateAsync,
) {
    state.update_async(
        |id| {
            // SAFETY: guaranteed by the caller
            unsafe { update(context, id, delta_time) }
        },
        &mut |action| {
            // SAFETY: guaranteed by the caller
            unsafe { send(emit, context, action) };
        },
    );
}

#[no_mangle]
pub extern "C" fn es_window_notifications_pending_messages(state: &WindowNotifications) -> usize {
    state.pending_messages()
}

#[no_mangle]
pub extern "C" fn es_window_notifications_popup_count(state: &WindowNotifications) -> usize {
    state.popup_count()
}

#[no_mangle]
pub extern "C" fn es_window_notifications_async_count(state: &WindowNotifications) -> usize {
    state.async_count()
}
