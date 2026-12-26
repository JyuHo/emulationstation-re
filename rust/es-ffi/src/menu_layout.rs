//! The base of the menus.

use crate::component_tree::Node;
use crate::list::List;
use crate::text::Text;
use es_utils::component::Pair;
use es_utils::menu_layout::{self, Buttons, Screen};
use es_utils::menu_widget::{Header, MenuView, Parts, Picture, Rows};

fn get(node: &mut Node) -> &mut MenuView {
    node.widget::<MenuView>().0
}

/// Makes a menu of a component.
#[no_mangle]
pub extern "C" fn es_menu_init(node: &mut Node) {
    node.widget = Some(Box::<MenuView>::default());
}

/// To call before the other functions when they may have changed.
#[no_mangle]
pub extern "C" fn es_menu_set_parts(node: &mut Node, parts: &Parts) {
    get(node).set_parts(*parts);
}

/// The height that it cannot pass. Returns whether it changes.
#[no_mangle]
pub extern "C" fn es_menu_set_most(node: &mut Node, most: f32) -> bool {
    get(node).set_most(most)
}

/// Returns whether it changes.
#[no_mangle]
pub extern "C" fn es_menu_set_tab(node: &mut Node, tab: i32) -> bool {
    get(node).set_tab(tab)
}

#[no_mangle]
pub extern "C" fn es_menu_tab(node: &mut Node) -> i32 {
    get(node).tab
}

/// Writes the width then the height. `rows`: the heights of those of the list.
///
/// # Safety
/// The list of the heights is valid.
#[no_mangle]
pub unsafe extern "C" fn es_menu_size(node: &mut Node, rows: List<f32>, size: &mut Pair) {
    // SAFETY: guaranteed by the caller
    *size = get(node).size(unsafe { rows.get() });
}

/// The heights of the rows around the list.
#[no_mangle]
pub extern "C" fn es_menu_rows(node: &mut Node) -> Rows {
    get(node).rows()
}

/// The part of the title that is above the subtitle.
#[no_mangle]
pub extern "C" fn es_menu_title_part(node: &mut Node) -> f32 {
    get(node).title_part()
}

/// The room of the title and of its picture.
#[no_mangle]
pub extern "C" fn es_menu_header(node: &mut Node, picture: Picture) -> Header {
    let (menu, state) = node.widget::<MenuView>();
    menu.header(picture, state.place.size[0])
}

/// The middle of the picture that is instead of the title.
#[no_mangle]
pub extern "C" fn es_menu_picture_place(node: &mut Node, out: &mut Pair) {
    let (menu, state) = node.widget::<MenuView>();
    let [x, y, _] = state.place.position;
    *out = menu.picture_place([x, y], state.place.size[0]);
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
