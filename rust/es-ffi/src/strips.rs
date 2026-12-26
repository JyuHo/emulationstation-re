//! The rows and the tabs of the menus.

use crate::component_tree::Node;
use crate::list::List;
use crate::widget::CppCanvas;
use es_utils::component::Area;
use es_utils::geometry::Transform;
use es_utils::menu_row::Row;
use es_utils::menu_strip::{RowLook, Strip, Style};
use std::ffi::c_void;

fn number(row: Option<usize>) -> i32 {
    row.map_or(-1, |row| row as i32)
}

/// Makes the rows of a menu of a component, or its tabs.
#[no_mangle]
pub extern "C" fn es_strip_init(node: &mut Node, is_tabs: bool) {
    node.widget = Some(Box::new(Strip::new(is_tabs)));
}

/// To call before the other functions when the rows or the cursor may have changed.
///
/// # Safety
/// The list of the rows is valid.
#[no_mangle]
pub unsafe extern "C" fn es_strip_set_rows(node: &mut Node, rows: List<Row>, cursor: i32) {
    // SAFETY: guaranteed by the caller
    let rows = unsafe { rows.get() };
    node.widget::<Strip>().0.set_rows(rows, cursor);
}

#[no_mangle]
pub extern "C" fn es_strip_set_style(node: &mut Node, style: &Style) {
    node.widget::<Strip>().0.style = *style;
}

#[no_mangle]
pub extern "C" fn es_strip_set_focused(node: &mut Node, is_focused: bool) {
    node.widget::<Strip>().0.is_focused = is_focused;
}

#[no_mangle]
pub extern "C" fn es_strip_is_focused(node: &mut Node) -> bool {
    node.widget::<Strip>().0.is_focused
}

#[no_mangle]
pub extern "C" fn es_strip_set_read_only(node: &mut Node, is_read_only: bool) {
    node.widget::<Strip>().0.is_read_only = is_read_only;
}

#[no_mangle]
pub extern "C" fn es_strip_is_read_only(node: &mut Node) -> bool {
    node.widget::<Strip>().0.is_read_only
}

/// Once the cursor has moved.
#[no_mangle]
pub extern "C" fn es_strip_select(node: &mut Node) {
    let (strip, state) = node.widget::<Strip>();
    strip.select(state.place.size);
}

/// Moves the rows to show the selected one.
#[no_mangle]
pub extern "C" fn es_strip_follow(node: &mut Node) {
    let (strip, state) = node.widget::<Strip>();
    strip.follow(state.place.size);
}

#[no_mangle]
pub extern "C" fn es_strip_camera(node: &mut Node) -> f32 {
    node.widget::<Strip>().0.camera
}

#[no_mangle]
pub extern "C" fn es_strip_set_camera(node: &mut Node, camera: f32) {
    node.widget::<Strip>().0.camera = camera;
}

#[no_mangle]
pub extern "C" fn es_strip_total(node: &mut Node) -> f32 {
    node.widget::<Strip>().0.total()
}

/// The first row from `cursor` that can be selected, or the one that is.
#[no_mangle]
pub extern "C" fn es_strip_selectable(node: &mut Node, cursor: i32, by: i32) -> i32 {
    node.widget::<Strip>().0.selectable(cursor, by)
}

/// The row to select when the wheel turns, or -1.
#[no_mangle]
pub extern "C" fn es_strip_wheel(node: &mut Node, by: i32) -> i32 {
    number(node.widget::<Strip>().0.wheel(by))
}

/// Finds the row under the mouse. Without `is_under`, there is none.
#[no_mangle]
pub extern "C" fn es_strip_point(
    node: &mut Node,
    context: *mut c_void,
    is_under: Option<extern "C" fn(*mut c_void, &Area) -> bool>,
) {
    let (strip, state) = node.widget::<Strip>();
    match is_under {
        Some(is_under) => strip.point(state.place.size, |area| is_under(context, &area)),
        None => strip.leave(),
    }
}

/// The button of the mouse is pressed. Gives the row to select, or -1.
#[no_mangle]
pub extern "C" fn es_strip_press(node: &mut Node, y: i32) -> i32 {
    number(node.widget::<Strip>().0.press(y))
}

/// True if this is a click on the selected row.
#[no_mangle]
pub extern "C" fn es_strip_release(node: &mut Node) -> bool {
    node.widget::<Strip>().0.release()
}

#[no_mangle]
pub extern "C" fn es_strip_drag(node: &mut Node, y: i32) {
    let (strip, state) = node.widget::<Strip>();
    strip.drag(y, state.place.size);
}

/// Gives the first row to draw, and the one after the last.
#[no_mangle]
pub extern "C" fn es_strip_seen(node: &mut Node, out: &mut [i32; 2]) {
    let (strip, state) = node.widget::<Strip>();
    let seen = strip.seen(state.place.size);
    *out = [seen.start as i32, seen.end as i32];
}

#[no_mangle]
pub extern "C" fn es_strip_look(node: &mut Node, row: usize, shows_mouse: bool) -> RowLook {
    node.widget::<Strip>().0.look(row, shows_mouse)
}

/// Between the tabs and the text of the selected one.
#[no_mangle]
pub extern "C" fn es_strip_render_selector(node: &mut Node, place: &Transform, canvas: &CppCanvas) {
    let (strip, state) = node.widget::<Strip>();
    strip.draw_tab_selector(state, place, &mut { canvas });
}
