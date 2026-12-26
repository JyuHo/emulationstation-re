//! The size of a menu.

use crate::list::List;
use crate::text::Text;
use es_utils::menu_layout::{self, Around, Buttons, Screen};

/// `subtitle`: its height, or null if there is none.
#[no_mangle]
pub extern "C" fn es_menu_title(screen: Screen, letters: f32, subtitle: Option<&f32>) -> f32 {
    screen.title(letters, subtitle.copied())
}

#[no_mangle]
pub extern "C" fn es_menu_title_part(screen: Screen, letters: f32, subtitle: f32) -> f32 {
    screen.title_part(letters, subtitle)
}

#[no_mangle]
pub extern "C" fn es_menu_width(screen: Screen) -> f32 {
    screen.menu_width()
}

#[no_mangle]
pub extern "C" fn es_menu_no_buttons(screen: Screen, text: f32) -> f32 {
    screen.no_buttons(text)
}

/// Writes the width then the height.
///
/// # Safety
/// The list of the heights is valid.
#[no_mangle]
pub unsafe extern "C" fn es_menu_size(
    screen: Screen,
    around: &Around,
    rows: List<f32>,
    size: &mut [f32; 2],
) {
    // SAFETY: guaranteed by the caller
    *size = screen.menu(*around, unsafe { rows.get() });
}

/// Writes the part of the width of each button in `parts`.
///
/// # Safety
/// The list is valid, and `parts` has room for as many numbers.
#[no_mangle]
pub unsafe extern "C" fn es_menu_button_row(
    screen: Screen,
    widths: List<f32>,
    height: f32,
    parts: *mut f32,
) -> Buttons {
    // SAFETY: guaranteed by the caller
    let widths = unsafe { widths.get() };
    let mut out = parts;
    screen.button_row(widths, height, |part| {
        // SAFETY: it is called once for each width
        unsafe {
            out.write(part);
            out = out.add(1);
        }
    })
}

/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_menu_button_column(
    screen: Screen,
    widths: List<f32>,
    height: f32,
) -> Buttons {
    // SAFETY: guaranteed by the caller
    screen.button_column(unsafe { widths.get() }, height)
}

/// The picture of an icon that the theme does not have, or an empty text.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_menu_icon_file(name: Text) -> Text {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    Text::from(menu_layout::icon_file(name).unwrap_or_default().as_bytes())
}

/// The letter of an icon that has no picture, or an empty text.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_menu_icon_letter(name: Text) -> Text {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    Text::from(
        menu_layout::icon_letter(name)
            .unwrap_or_default()
            .as_bytes(),
    )
}
