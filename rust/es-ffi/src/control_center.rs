//! What the panel shown over a game asks from the desktop and from the emulators.

use crate::settings::to_path;
use crate::text::{sink, Append, Text};
use es_utils::control_center as rules;
use es_utils::control_center::PollState;
use es_utils::desktop_sound::Mixer;
use es_utils::panel_states::{
    free_melonds_slot, make_newest_of_azahar, melonds_file, saves_with_hotkey,
};
use es_utils::screenshot::{take, Screen};
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn es_mixer_find() -> Mixer {
    Mixer::find()
}

#[no_mangle]
pub extern "C" fn es_mixer_volume(mixer: Mixer) -> i32 {
    mixer.volume()
}

#[no_mangle]
pub extern "C" fn es_mixer_set_volume(mixer: Mixer, volume: i32) {
    mixer.set_volume(volume);
}

/// Writes a picture of the whole screen. `display`: `$DISPLAY`, or an empty text.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_screenshot(
    file: Text,
    is_wayland: bool,
    display: Text,
    width: i32,
    height: i32,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (file, display) = unsafe { (file.get(), display.get()) };
    let screen = Screen {
        is_wayland,
        display: std::str::from_utf8(display).unwrap_or_default(),
        size: (width, height),
    };
    take(to_path(file), screen)
}

/// Gives the file of a state of melonDS. Nothing if there is no such slot.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_melonds_state(
    saves: Text,
    system: Text,
    game: Text,
    slot: i32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let file = unsafe { melonds_file(saves.get(), system.get(), game.get(), slot) };
    if let Some(file) = file {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(&file) };
    }
}

/// The first slot of melonDS that is not used, or 0.
///
/// # Safety
/// There are `count` numbers.
#[no_mangle]
pub unsafe extern "C" fn es_melonds_free_slot(used: *const i32, count: usize) -> i32 {
    let used = match count {
        0 => &[],
        // SAFETY: guaranteed by the caller
        _ => unsafe { std::slice::from_raw_parts(used, count) },
    };
    free_melonds_slot(used).unwrap_or_default()
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_emulator_saves_with_hotkey(emulator: Text) -> bool {
    // SAFETY: guaranteed by the caller
    saves_with_hotkey(unsafe { emulator.get() })
}

/// Azahar can only load its newest state: this one gets the date `now`, in seconds. False if it is not a state.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_azahar_make_newest(file: Text, now: u64) -> bool {
    // SAFETY: guaranteed by the caller
    make_newest_of_azahar(to_path(unsafe { file.get() }), now).is_ok()
}

/// `EsControlCenterPoll` of `es_rust_control_center.h`.
#[repr(C)]
pub struct PollStateView {
    pressed_polls: i32,
    ignore_until_release: bool,
}

#[repr(C)]
pub struct PollResultView {
    opens: bool,
    state: PollStateView,
}

#[no_mangle]
pub extern "C" fn es_control_center_poll(pressed: bool, state: &PollStateView) -> PollResultView {
    let mut poll = PollState {
        pressed_polls: state.pressed_polls,
        ignore_until_release: state.ignore_until_release,
    };
    let opens = poll.poll(pressed);
    PollResultView {
        opens,
        state: PollStateView {
            pressed_polls: poll.pressed_polls,
            ignore_until_release: poll.ignore_until_release,
        },
    }
}

#[no_mangle]
pub extern "C" fn es_control_center_pressed_polls(count: i32, pressed: bool) -> i32 {
    rules::pressed_polls(count, pressed)
}

#[no_mangle]
pub extern "C" fn es_control_center_axis_held(value: i16, rest: i16) -> bool {
    rules::axis_held(value, rest)
}

/// `EsControlCenterSaveStates` of `es_rust_control_center.h`.
#[repr(C)]
pub struct SaveStateOptionsView {
    available: bool,
    creatable: bool,
    via_hotkey: bool,
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_control_center_save_states(
    emulator: Text,
    has_save_button: bool,
    repository_enabled: bool,
) -> SaveStateOptionsView {
    // SAFETY: guaranteed by the caller
    // SAFETY: guaranteed by the caller
    let emulator = unsafe { emulator.get() };
    let options = rules::save_state_options(emulator, has_save_button, repository_enabled);
    SaveStateOptionsView {
        available: options.available,
        creatable: options.creatable,
        via_hotkey: options.via_hotkey,
    }
}

/// Whether a save state is listed in the control center.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_control_center_state_listed(
    slot: i32,
    slot_valid: bool,
    config_emulator: Text,
    config_active: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let config_emulator = unsafe { config_emulator.get() };
    rules::state_listed(slot, slot_valid, config_emulator, config_active)
}

#[no_mangle]
pub extern "C" fn es_control_center_is_auto_slot(slot: i32) -> bool {
    rules::is_auto_slot(slot)
}

#[no_mangle]
pub extern "C" fn es_control_center_melonds_slot_valid(slot: i32) -> bool {
    rules::melonds_slot_valid(slot)
}

/// Whether the exit chord was pressed twice in a row; updates `polls`.
#[no_mangle]
pub extern "C" fn es_control_center_exit_poll(pressed: bool, polls: &mut i32) -> bool {
    rules::exit_poll(polls, pressed)
}

/// Counts the time between two readings of the memory: true when it is time to read it again.
#[no_mangle]
pub extern "C" fn es_control_center_refresh_due(timer: &mut i32, delta: i32) -> bool {
    es_utils::control_center::refresh_due(timer, delta)
}
