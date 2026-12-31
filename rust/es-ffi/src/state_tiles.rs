//! The window of the save states of a game.

use crate::list::List;
use crate::text::{sink, Append, Text};
use es_utils::state_tiles::{self, EmulatorNumbers, SaveState, Tile};
use std::ffi::c_void;

/// Gives the tiles of the window, in their order.
///
/// # Safety
/// The list is valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_state_tiles(
    states: List<SaveState>,
    has_auto_save: bool,
    context: *mut c_void,
    add: unsafe extern "C" fn(context: *mut c_void, tile: Tile),
) {
    // SAFETY: guaranteed by the caller
    for tile in state_tiles::tiles(unsafe { states.get() }, has_auto_save) {
        // SAFETY: guaranteed by the caller
        unsafe { add(context, tile) };
    }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_state_tile_emulator(
    emulator: Text,
    core: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (emulator, core, mut out) = unsafe { (emulator.get(), core.get(), sink(out, append)) };
    out(&state_tiles::emulator_name(emulator, core));
}

#[repr(C)]
pub struct GridTheme {
    slots: i32,
    screen_width: f32,
    screen_height: f32,
    font_size: f32,
    font_path: Text,
    selector_color: u32,
    text_color: u32,
    selected_color: u32,
}

/// # Safety
/// `theme` is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_state_grid_theme(theme: &GridTheme, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let font_path = unsafe { theme.font_path.get() };
    let xml = state_tiles::grid_theme(&state_tiles::GridTheme {
        slots: theme.slots,
        screen_width: theme.screen_width,
        screen_height: theme.screen_height,
        font_size: theme.font_size,
        font_path,
        selector_color: theme.selector_color,
        text_color: theme.text_color,
        selected_color: theme.selected_color,
    });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&xml) };
}

/// # Safety
/// The texts are valid and `numbers` comes from `es_state_emulators_new`.
#[no_mangle]
pub unsafe extern "C" fn es_state_emulators_new() -> *mut EmulatorNumbers {
    Box::into_raw(Box::default())
}

/// # Safety
/// The numbers come from `es_state_emulators_new`, and are not used any more.
#[no_mangle]
pub unsafe extern "C" fn es_state_emulators_close(numbers: *mut EmulatorNumbers) {
    if !numbers.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(numbers) });
    }
}

/// # Safety
/// The numbers come from `es_state_emulators_new`, and the texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_state_emulator_number(
    numbers: &mut EmulatorNumbers,
    directory: Text,
    emulator: Text,
    core: Text,
    file: Text,
    is_active: bool,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let (directory, emulator, core, file) =
        unsafe { (directory.get(), emulator.get(), core.get(), file.get()) };
    numbers.of([directory, emulator, core, file], is_active)
}
