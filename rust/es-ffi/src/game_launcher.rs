//! What ES gives es-launcher to start a game: the emulator, the core and the overrides.

use crate::text::{sink, Append, Text, Texts};
use es_utils::game_launcher::{self, LauncherAction};
use std::ffi::c_void;

/// `EsGameSelection` of `es_rust.h`. The texts point into the arguments or are static.
#[repr(C)]
pub struct SelectionView {
    emulator: Text,
    core: Text,
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_base_selection(
    game_emulator: Text,
    game_core: Text,
    has_challenge: bool,
    challenge_core: Text,
    has_versus: bool,
    versus_flycast: bool,
    versus_core: Text,
) -> SelectionView {
    // SAFETY: guaranteed by the caller
    let game_emulator = unsafe { game_emulator.get() };
    // SAFETY: guaranteed by the caller
    let game_core = unsafe { game_core.get() };
    let challenge_core = if has_challenge {
        // SAFETY: guaranteed by the caller
        Some(unsafe { challenge_core.get() })
    } else {
        None
    };
    let versus_core = if has_versus {
        // SAFETY: guaranteed by the caller
        unsafe { versus_core.get() }
    } else {
        b""
    };
    let versus = has_versus.then_some((versus_flycast, versus_core));
    let selection = game_launcher::base_selection(game_emulator, game_core, challenge_core, versus);
    SelectionView {
        emulator: selection.emulator.into(),
        core: selection.core.into(),
    }
}

/// The place of the core asked by the netplay host, or -1.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_netplay_core(
    selected_core: Text,
    requested_core: Text,
    cores: Texts,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let (selected_core, requested_core) = unsafe { (selected_core.get(), requested_core.get()) };
    // SAFETY: guaranteed by the caller
    let cores = unsafe { cores.get() };
    match game_launcher::netplay_core(selected_core, requested_core, &cores) {
        Some(index) => index as i32,
        None => -1,
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_eslauncher_action(value: Text, is_locked: bool) -> LauncherAction {
    // SAFETY: guaranteed by the caller
    game_launcher::eslauncher_action(unsafe { value.get() }, is_locked)
}

/// `EsSaveStateChoice` of `es_rust.h`.
#[repr(C)]
pub struct SaveStateChoiceView {
    auto_save: bool,
    has_slot: bool,
    slot: i32,
    has_file: bool,
}

#[no_mangle]
pub extern "C" fn es_game_save_state(valid: bool, slot: i32) -> SaveStateChoiceView {
    let choice = game_launcher::save_state_choice(valid, slot);
    SaveStateChoiceView {
        auto_save: choice.auto_save,
        has_slot: choice.slot.is_some(),
        slot: choice.slot.unwrap_or_default(),
        has_file: choice.has_file,
    }
}

/// The latest slot, or -1 when save states are disabled.
///
/// # Safety
/// `slots` has `count` entries.
#[no_mangle]
pub unsafe extern "C" fn es_game_latest_save_slot(
    enabled: bool,
    slots: *const i32,
    count: usize,
) -> i32 {
    let slots = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(slots, count) }
    };
    game_launcher::latest_save_slot(enabled, slots).unwrap_or(-1)
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_save_state_active(
    config_emulator: Text,
    config_core: Text,
    default_emulator: Text,
    default_core: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (config_emulator, config_core, default_emulator, default_core) = unsafe {
        (
            config_emulator.get(),
            config_core.get(),
            default_emulator.get(),
            default_core.get(),
        )
    };
    game_launcher::save_state_active(config_emulator, config_core, default_emulator, default_core)
}

/// The path of a folder, or the fallback when it is empty.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_path_or_default(
    path: Text,
    fallback: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    // SAFETY: guaranteed by the caller
    let (path, fallback) = unsafe { (path.get(), fallback.get()) };
    let result = game_launcher::path_or_default(path, fallback);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&result) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_subpath(
    folder: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    // SAFETY: guaranteed by the caller
    let (folder, name) = unsafe { (folder.get(), name.get()) };
    let result = game_launcher::subpath(folder, name);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&result) }
}

/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_non_empty_paths(paths: Texts, out: *mut c_void, add: Append) {
    // SAFETY: guaranteed by the caller
    // SAFETY: guaranteed by the caller
    let values = unsafe { paths.get() };
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add) };
    for path in game_launcher::non_empty_paths(&values) {
        add(&path);
    }
}

#[repr(C)]
pub struct NetplayView {
    mode: u8,
    host: Text,
    port: i32,
    password: Text,
    session: Text,
}

/// Gives the NetPlay fields for a launch. False when NetPlay is disabled.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_netplay(
    mode: i32,
    ip: Text,
    port: i32,
    password: Text,
    session: Text,
    out: &mut NetplayView,
) -> bool {
    // SAFETY: guaranteed by the caller
    let values = unsafe { (ip.get(), password.get(), session.get()) };
    let Some(result) = game_launcher::netplay(mode, values.0, port, values.1, values.2) else {
        return false;
    };
    *out = NetplayView {
        mode: result.mode,
        host: result.host.into(),
        port: result.port,
        password: result.password.into(),
        session: result.session.into(),
    };
    true
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_use_x11_env(
    control_center: bool,
    video_driver: Text,
    has_display: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    // SAFETY: guaranteed by the caller
    let video_driver = unsafe { video_driver.get() };
    game_launcher::use_x11_env(control_center, video_driver, has_display)
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub extern "C" fn es_game_launch_id(pid: i32, tick: i64, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&game_launcher::launch_id(pid, tick)) }
}
