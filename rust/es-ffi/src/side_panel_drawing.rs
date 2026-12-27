//! What is drawn in the panel shown over a game.

use crate::list::List;
use es_utils::side_panel::Layout;
use es_utils::side_panel_drawing::{self, Shape, State};

/// Gives each shape to draw before the texts. `buttons`: how many each shortcut has, for those that are seen.
///
/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_side_panel_under(
    layout: &Layout,
    state: &State,
    buttons: List<u32>,
    draw: extern "C" fn(&Shape),
) {
    // SAFETY: guaranteed by the caller
    let buttons = unsafe { buttons.get() };
    for shape in side_panel_drawing::under(layout, state, buttons) {
        draw(&shape);
    }
}

/// The same after the pictures.
#[no_mangle]
pub extern "C" fn es_side_panel_over(layout: &Layout, state: &State, draw: extern "C" fn(&Shape)) {
    for shape in side_panel_drawing::over(layout, state) {
        draw(&shape);
    }
}
