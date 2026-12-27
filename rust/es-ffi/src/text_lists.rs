//! The lists of the games and of the systems.

use crate::component_tree::Node;
use crate::widget::CppCanvas;
use es_utils::component::{Area, Pair};
use es_utils::geometry::Transform;
use es_utils::text_list::{Options, RowText, TextList};
use std::ffi::c_void;

/// Makes a list of a component. Its options do not move as long as the component is there.
#[no_mangle]
pub extern "C" fn es_text_list_init(node: &mut Node) -> *mut Options {
    node.widget = Some(Box::<TextList>::default());
    &mut node.widget::<TextList>().0.options
}

/// To call before the other functions when the rows or the cursor may have changed.
#[no_mangle]
pub extern "C" fn es_text_list_set_rows(node: &mut Node, count: usize, cursor: i32) {
    node.widget::<TextList>().0.set_rows(count, cursor);
}

#[no_mangle]
pub extern "C" fn es_text_list_row_height(node: &mut Node) -> f32 {
    let (list, state) = node.widget::<TextList>();
    list.row_height(state.place.size)
}

/// Puts the selected row in the middle.
#[no_mangle]
pub extern "C" fn es_text_list_follow(node: &mut Node) {
    let (list, state) = node.widget::<TextList>();
    list.follow(state.place.size);
}

#[no_mangle]
pub extern "C" fn es_text_list_camera(node: &mut Node) -> f32 {
    node.widget::<TextList>().0.camera
}

#[no_mangle]
pub extern "C" fn es_text_list_set_camera(node: &mut Node, camera: f32) {
    node.widget::<TextList>().0.camera = camera;
}

/// Gives the first row to draw, and the one after the last.
#[no_mangle]
pub extern "C" fn es_text_list_seen(node: &mut Node, out: &mut [i32; 2]) {
    let (list, state) = node.widget::<TextList>();
    let seen = list.seen(state.place.size);
    *out = [seen.start as i32, seen.end as i32];
}

/// Where a row that is seen starts.
#[no_mangle]
pub extern "C" fn es_text_list_top(node: &mut Node, row: usize) -> f32 {
    let (list, state) = node.widget::<TextList>();
    list.top(row, state.place.size)
}

/// Once the cursor has moved, or the list is shown again.
#[no_mangle]
pub extern "C" fn es_text_list_stop_text(node: &mut Node) {
    node.widget::<TextList>().0.stop_text();
}

/// Moves the text of the selected row when it is too long. `letters`: the width of the letters of the font.
#[no_mangle]
pub extern "C" fn es_text_list_move_text(node: &mut Node, elapsed: i32, length: f32, letters: f32) {
    let (list, state) = node.widget::<TextList>();
    list.move_text(elapsed, length, letters, state.place.size);
}

/// Gives how the text of a row is drawn, from its size and the number of its color.
#[no_mangle]
pub extern "C" fn es_text_list_text(
    node: &mut Node,
    row: usize,
    text: &Pair,
    color: u32,
    out: &mut RowText,
) {
    let (list, state) = node.widget::<TextList>();
    *out = list.text(row, *text, color as usize, state.place.size);
}

/// The bar behind the text of a row, if it has one.
#[no_mangle]
pub extern "C" fn es_text_list_draw_bar(
    node: &mut Node,
    row: usize,
    place: &Transform,
    canvas: &CppCanvas,
) {
    let (list, state) = node.widget::<TextList>();
    list.draw_bar(row, state, place, &mut { canvas });
}

/// Finds the row under the mouse. Without `is_under`, there is none.
#[no_mangle]
pub extern "C" fn es_text_list_point(
    node: &mut Node,
    context: *mut c_void,
    is_under: Option<extern "C" fn(*mut c_void, &Area) -> bool>,
) {
    let (list, state) = node.widget::<TextList>();
    match is_under {
        Some(is_under) => list.point(state.place.size, |area| is_under(context, &area)),
        None => list.leave(),
    }
}

/// The button of the mouse is pressed. Gives the row to select, or -1.
#[no_mangle]
pub extern "C" fn es_text_list_press(node: &mut Node, y: i32) -> i32 {
    let row = node.widget::<TextList>().0.press(y);
    row.map_or(-1, |row| row as i32)
}

/// True if this is a click on the row that was already selected.
#[no_mangle]
pub extern "C" fn es_text_list_release(node: &mut Node) -> bool {
    node.widget::<TextList>().0.release()
}

#[no_mangle]
pub extern "C" fn es_text_list_drag(node: &mut Node, y: i32) {
    let (list, state) = node.widget::<TextList>();
    list.drag(y, state.place.size);
}

/// The button is not kept any more on its row.
#[no_mangle]
pub extern "C" fn es_text_list_stop_press(node: &mut Node) {
    node.widget::<TextList>().0.stop_press();
}

/// True when the button has been kept long enough.
#[no_mangle]
pub extern "C" fn es_text_list_is_kept(node: &mut Node, elapsed: i32) -> bool {
    node.widget::<TextList>().0.is_kept(elapsed)
}
