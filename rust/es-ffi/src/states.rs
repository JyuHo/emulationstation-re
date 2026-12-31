//! The saved states of the games.

use crate::list::List;
use crate::text::{sink, Append, Text};
use es_utils::state_config::{self, GameKey, Key};
use es_utils::states::{next_free_slot, next_slot, renumber, screenshot, Patterns, State};
use std::ffi::c_void;

/// `EsStatePatterns` of `es_rust.h`.
#[repr(C)]
pub struct PatternsData {
    file: Text,
    image: Text,
    autosave_file: Text,
    autosave_image: Text,
    rom_group: i32,
    slot_group: i32,
    extra_group: i32,
}

/// `EsState` of `es_rust.h`.
#[repr(C)]
pub struct StateData {
    game: Text,
    extra: Text,
    slot: i32,
    file_pattern: Text,
    image_pattern: Text,
    image: Text,
}

/// Gives to `set` what the name of a file tells. False if it is not the one of a state.
///
/// # Safety
/// The texts are valid, and `set` accepts `out` and copies the texts it keeps.
#[no_mangle]
pub unsafe extern "C" fn es_state_read(
    patterns: &PatternsData,
    name: Text,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, state: &StateData),
) -> bool {
    // SAFETY: guaranteed by the caller
    let (patterns, name) = unsafe {
        let patterns = Patterns {
            file: patterns.file.get(),
            image: patterns.image.get(),
            autosave_file: patterns.autosave_file.get(),
            autosave_image: patterns.autosave_image.get(),
            rom_group: patterns.rom_group,
            slot_group: patterns.slot_group,
            extra_group: patterns.extra_group,
        };
        (patterns, name.get())
    };
    let Some(state) = State::read(&patterns, name) else {
        return false;
    };
    let data = StateData {
        game: state.game.into(),
        extra: state.extra.into(),
        slot: state.slot.unwrap_or(-1),
        file_pattern: state.file_pattern[..].into(),
        image_pattern: state.image_pattern[..].into(),
        image: state.image[..].into(),
    };
    // SAFETY: guaranteed by the caller
    unsafe { set(out, &data) }
    true
}

/// The slot after the last one, or -99 if there are only automatic states.
///
/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_state_next_slot(slots: List<i32>, first: i32) -> i32 {
    // SAFETY: guaranteed by the caller
    next_slot(unsafe { slots.get() }, first).unwrap_or(-99)
}

/// Gives the place in the list and the new slot of each state to move, in the order to do it.
///
/// # Safety
/// The list is valid, and `change` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_state_renumber(
    slots: List<i32>,
    first: i32,
    out: *mut c_void,
    change: unsafe extern "C" fn(out: *mut c_void, state: usize, slot: i32),
) {
    // SAFETY: guaranteed by the caller
    for (state, slot) in renumber(unsafe { slots.get() }, first) {
        // SAFETY: guaranteed by the caller
        unsafe { change(out, state, slot) }
    }
}

/// `EsStateConfigKey` of `es_rust.h`.
#[repr(C)]
pub struct ConfigKey {
    directory: Text,
    emulator: Text,
    core: Text,
    file: Text,
}

impl ConfigKey {
    /// # Safety
    /// The texts are valid.
    unsafe fn get(&self) -> Key<'_> {
        // SAFETY: guaranteed by the caller
        unsafe {
            Key {
                directory: self.directory.get(),
                emulator: self.emulator.get(),
                core: self.core.get(),
                file: self.file.get(),
            }
        }
    }
}

/// The folder of the states of a layout.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_state_directory(
    template: Text,
    system: Text,
    emulator: Text,
    core: Text,
    saves: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (template, system, emulator, core, saves) = unsafe {
        (
            template.get(),
            system.get(),
            emulator.get(),
            core.get(),
            saves.get(),
        )
    };
    let path = state_config::directory(template, system, emulator, core, saves);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// Whether a layout is the one of the game's emulator and core.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_state_is_active(
    emulator: Text,
    core: Text,
    default_emulator: Text,
    default_core: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (emulator, core, default_emulator, default_core) = unsafe {
        (
            emulator.get(),
            core.get(),
            default_emulator.get(),
            default_core.get(),
        )
    };
    state_config::is_active(emulator, core, default_emulator, default_core)
}

/// Whether two layouts are the same.
///
/// # Safety
/// The keys are valid.
#[no_mangle]
pub unsafe extern "C" fn es_state_same(a: &ConfigKey, b: &ConfigKey) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { a.get().same(&b.get()) }
}

/// The kind of name of the games of a layout (`EsStateGameKey`).
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_state_game_key_kind(game_key: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    let game_key = unsafe { game_key.get() };
    GameKey::from_name(game_key) as u8
}

/// `EsStateLayoutName` of `es_rust.h`.
#[repr(C)]
pub struct LayoutName {
    emulator: Text,
    core: Text,
}

/// The place of the layout of the automatic state of a game, or -1 when there is none.
///
/// # Safety
/// The list and the texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_state_choose_auto_save(
    layouts: *const LayoutName,
    count: usize,
    emulator: Text,
    core: Text,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let layouts = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(layouts, count) }
    };
    let names: Vec<(&[u8], &[u8])> = layouts
        .iter()
        .map(|layout| {
            // SAFETY: guaranteed by the caller
            unsafe { (layout.emulator.get(), layout.core.get()) }
        })
        .collect();
    // SAFETY: guaranteed by the caller
    let (emulator, core) = unsafe { (emulator.get(), core.get()) };
    state_config::choose_auto_save(&names, emulator, core)
        .and_then(|place| i32::try_from(place).ok())
        .unwrap_or(-1)
}

/// `EsStateConfigRef` of `es_rust.h`.
#[repr(C)]
pub struct ConfigRef {
    emulator: Text,
    core: Text,
}

impl ConfigRef {
    /// # Safety
    /// The texts are valid.
    unsafe fn values(&self) -> (&[u8], &[u8]) {
        // SAFETY: guaranteed by the caller
        unsafe { (self.emulator.get(), self.core.get()) }
    }
}

/// Whether a state names another emulator than the one of the game.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_state_selection_has_explicit(emulator: Text) -> bool {
    // SAFETY: guaranteed by the caller
    state_config::has_explicit(Some(unsafe { emulator.get() }))
}

/// The emulator to launch a game with, from the one of a state.
///
/// # Safety
/// The texts are valid, and the result points into them.
#[no_mangle]
pub unsafe extern "C" fn es_state_selection_emulator(current: Text, config: ConfigRef) -> Text {
    // SAFETY: guaranteed by the caller
    let (current, emulator) = unsafe { (current.get(), config.emulator.get()) };
    state_config::emulator_for(current, Some(emulator)).into()
}

/// The core to launch a game with, from the layout of a state.
///
/// # Safety
/// The texts are valid, and the result points into them.
#[no_mangle]
pub unsafe extern "C" fn es_state_selection_core(current: Text, config: ConfigRef) -> Text {
    // SAFETY: guaranteed by the caller
    let (current, config) = unsafe { (current.get(), config.values()) };
    state_config::core_for(current, Some(config)).into()
}

/// The slot after the last one, or -99 when save states are disabled or there are only automatic states.
///
/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_state_next_free_slot(
    enabled: bool,
    slots: List<i32>,
    first: i32,
) -> i32 {
    // SAFETY: guaranteed by the caller
    next_free_slot(enabled, unsafe { slots.get() }, first)
}

/// Gives the place in the list and the new slot of each state to move, in the order to do it, if save states are
/// enabled. True if the states were looked at.
///
/// # Safety
/// The list is valid, and `change` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_state_renumber_if(
    enabled: bool,
    slots: List<i32>,
    first: i32,
    out: *mut c_void,
    change: unsafe extern "C" fn(out: *mut c_void, state: usize, slot: i32),
) -> bool {
    if !enabled {
        return false;
    }
    // SAFETY: guaranteed by the caller
    for (state, slot) in renumber(unsafe { slots.get() }, first) {
        // SAFETY: guaranteed by the caller
        unsafe { change(out, state, slot) }
    }
    true
}

/// The screenshot of a state: the file beside it, or the image that its layout names.
///
/// # Safety
/// The texts are valid, and `exists` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_state_screenshot(
    file: Text,
    folder: Text,
    image: Text,
    context: *mut c_void,
    exists: unsafe extern "C" fn(context: *mut c_void, path: Text) -> bool,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (file, folder, image) = unsafe { (file.get(), folder.get(), image.get()) };
    let found = screenshot(file, folder, image, |path| {
        // SAFETY: guaranteed by the caller
        unsafe { exists(context, path.into()) }
    });
    if let Some(path) = &found {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(path) }
    }
    found.is_some()
}
