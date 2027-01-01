//! What the panel shown over a game does with the buttons, and what it says.

use crate::settings_page::Label;
use crate::text::{ByValue, Text, Texts};
use es_utils::game_pause::{GamePause, Order};
use es_utils::side_panel::{Content, Layout};
use es_utils::side_panel_drawing::State;
use es_utils::side_panel_state::{self as panel, Answer, Key, Options, Panel, Row, Save};
use std::ffi::c_void;

/// `saves`: how many there are.
#[no_mangle]
pub extern "C" fn es_panel_new(options: Options, volume: i32, saves: i32) -> Panel {
    Panel::new(options, volume, saves)
}

/// The place of a row of the main page, or -1.
#[no_mangle]
pub extern "C" fn es_panel_place(panel: &Panel, ByValue(row): ByValue<Row>) -> i32 {
    panel.place(row)
}

#[no_mangle]
pub extern "C" fn es_panel_press(panel: &mut Panel, ByValue(key): ByValue<Key>) -> Answer {
    panel.press(key)
}

#[no_mangle]
pub extern "C" fn es_panel_set_saves(panel: &mut Panel, saves: i32, has_saves: bool) {
    panel.set_saves(saves, has_saves);
}

/// Says when the game under the panel stops. The times are in milliseconds.
#[no_mangle]
pub extern "C" fn es_game_pause_follow(
    pause: &mut GamePause,
    is_wanted: bool,
    is_held: bool,
    elapsed: i32,
) -> Order {
    pause.follow(is_wanted, is_held, elapsed)
}

/// The emulator made its save.
#[no_mangle]
pub extern "C" fn es_panel_saved(panel: &mut Panel, saves: i32, has_saves: bool) {
    panel.saved(saves, has_saves);
}

/// What a row of the page of the saves shows: the place of a save, -1 to make a new one, or -2 for nothing. `seen` is
/// counted from the first row that is seen.
#[no_mangle]
pub extern "C" fn es_panel_seen_save(panel: &Panel, seen: i32) -> i32 {
    match panel.seen_save(seen) {
        Save::At(at) => at,
        Save::New => -1,
        Save::None => -2,
    }
}

#[repr(C)]
pub struct Words {
    title: Label,
    hint: Label,
    is_warning: bool,
}

/// The top and the bottom of the panel. The texts are constants.
#[no_mangle]
pub extern "C" fn es_panel_words(panel: &Panel) -> Words {
    let words = panel.words();
    Words {
        title: words.title.into(),
        hint: words.hint.into(),
        is_warning: words.is_warning,
    }
}

/// Gives the buttons that ES shows at the bottom of the screen. The texts are constants.
///
/// # Safety
/// `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_panel_help(
    panel: &Panel,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, button: Text, label: Label),
) {
    for (button, label) in panel.help() {
        // SAFETY: guaranteed by the caller
        unsafe { add(context, button.as_bytes().into(), (*label).into()) };
    }
}

/// Gives the shortcuts, with the pictures of their buttons: a file, or the name of a button.
///
/// # Safety
/// `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_panel_shortcuts(
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, label: Label, buttons: Texts),
) {
    for (label, buttons) in panel::SHORTCUTS {
        let buttons: Vec<Text> = buttons.iter().map(|b| b.as_bytes().into()).collect();
        // SAFETY: guaranteed by the caller
        unsafe { add(context, (*label).into(), buttons.as_slice().into()) };
    }
}

/// Changes what the layout must know of the panel. The rest is the size of the screen and of the fonts.
#[no_mangle]
pub extern "C" fn es_panel_fill_content(panel: &Panel, content: &mut Content) {
    panel.fill_content(content);
}

#[no_mangle]
pub extern "C" fn es_panel_follow_layout(panel: &mut Panel, layout: &Layout) {
    panel.follow_layout(layout);
}

/// Changes what the drawing must know of the panel. The rest is the colors and the memory.
#[no_mangle]
pub extern "C" fn es_panel_fill_state(panel: &Panel, state: &mut State) {
    panel.fill_state(state);
}
