//! The configuration of the pads.

use crate::text::Text;
use es_utils::pad_config::{self, HeldButton, Sign};

/// The direction of the left stick that does the same as a direction of the pad, or an empty text.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_input_stick(direction: Text, is_reversed: &mut bool) -> Text {
    // SAFETY: guaranteed by the caller
    let (stick, reversed) = pad_config::stick(unsafe { direction.get() }).unwrap_or_default();
    *is_reversed = reversed;
    stick.as_bytes().into()
}

/// What a button is called: the text of ES, or `button`.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_button_sign(button: Text, sign: Sign, is_a_south: bool) -> Text {
    // SAFETY: guaranteed by the caller
    let name = unsafe { button.get() };
    let sign = pad_config::button_sign(name, sign, is_a_south);
    sign.map_or(button, |sign| sign.as_bytes().into())
}

/// An input was used. Returns whether the button was pressed and released before it was held.
#[no_mangle]
pub extern "C" fn es_held_button_input(
    button: &mut HeldButton,
    is_button: bool,
    is_down: bool,
) -> bool {
    button.input(is_button.then_some(is_down))
}

/// Returns whether the button is now held.
#[no_mangle]
pub extern "C" fn es_held_button_wait(button: &mut HeldButton, time: i32) -> bool {
    button.wait(time)
}
