//! The window of the save states of a game.

use crate::list::List;
use crate::text::{sink, Append, ByValue, Text};
use es_utils::state_tiles::{
    self, Action, CenterAnimation, EmulatorNumbers, Kind, SaveState, Tile, WindowInputs,
    WindowLayout,
};
use es_utils::theme_page::Shown;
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

#[repr(C)]
pub struct Piece {
    text: Text,
    is_translated: bool,
}

impl From<Shown<'_>> for Piece {
    fn from(piece: Shown) -> Self {
        Self {
            text: piece.text.into(),
            is_translated: piece.is_translated,
        }
    }
}

type Say = unsafe extern "C" fn(context: *mut c_void, piece: Piece);

/// The title written at the top of a tile.
///
/// # Safety
/// `say` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_state_tile_title(
    ByValue(kind): ByValue<Kind>,
    slot: i32,
    context: *mut c_void,
    say: Say,
) {
    let mut out = |piece: Shown| {
        // SAFETY: guaranteed by the caller
        unsafe { say(context, piece.into()) }
    };
    state_tiles::tile_title(kind, slot, &mut out);
}

/// The picture of a tile: its screenshot, or the image of the game.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_state_tile_picture(
    screenshot: Text,
    game: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (screenshot, game) = unsafe { (screenshot.get(), game.get()) };
    let picture = state_tiles::tile_picture(screenshot, game);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(picture) }
}

/// The rows and columns of the save state window.
#[no_mangle]
pub extern "C" fn es_state_window_layout(input: &WindowInputs) -> WindowLayout {
    state_tiles::window_layout(input)
}

/// The animation that opens the window from the bottom of the screen.
#[no_mangle]
pub extern "C" fn es_state_center_animation(
    screen_width: f32,
    screen_height: f32,
) -> CenterAnimation {
    state_tiles::center_animation(screen_width, screen_height)
}

/// What a key asks the save state window to do.
#[no_mangle]
pub extern "C" fn es_state_input_action(
    is_down: bool,
    back_or_l3: bool,
    ok: bool,
    y: bool,
    x: bool,
) -> Action {
    state_tiles::input_action(is_down, back_or_l3, ok, y, x)
}

/// The slot to copy a state to. True when there is one.
#[no_mangle]
pub extern "C" fn es_state_copy_slot(
    next_free: i32,
    first_slot: i32,
    has_config: bool,
    out: &mut i32,
) -> bool {
    let Some(slot) = state_tiles::copy_slot(next_free, first_slot, has_config) else {
        return false;
    };
    *out = slot;
    true
}

#[no_mangle]
pub extern "C" fn es_state_has_file(has_tile: bool, has_file_name: bool) -> bool {
    state_tiles::has_file(has_tile, has_file_name)
}

#[no_mangle]
pub extern "C" fn es_state_is_incremental(
    can_increment: bool,
    has_config: bool,
    config_incremental: bool,
    repository_incremental: bool,
) -> bool {
    state_tiles::is_incremental(
        can_increment,
        has_config,
        config_incremental,
        repository_incremental,
    )
}

#[no_mangle]
pub extern "C" fn es_state_has_auto_save(repository_supports: bool, setting_is_one: bool) -> bool {
    state_tiles::has_auto_save(repository_supports, setting_is_one)
}
