//! The bars of the lists.

use crate::component_tree::Node;
use crate::text::Text;
use es_utils::component::{Area, Pair};
use es_utils::scrollbar::{Scrollbar, Side};

/// Makes a bar of a component.
#[no_mangle]
pub extern "C" fn es_scrollbar_init(node: &mut Node) {
    node.widget = Some(Box::<Scrollbar>::default());
}

#[no_mangle]
pub extern "C" fn es_scrollbar_enable(node: &mut Node, is_enabled: bool) {
    node.widget::<Scrollbar>().0.is_enabled = is_enabled;
}

#[no_mangle]
pub extern "C" fn es_scrollbar_is_enabled(node: &mut Node) -> bool {
    node.widget::<Scrollbar>().0.is_enabled
}

#[no_mangle]
pub extern "C" fn es_scrollbar_set_color(node: &mut Node, color: u32) {
    node.widget::<Scrollbar>().0.color = color;
}

/// A part of the screen.
#[no_mangle]
pub extern "C" fn es_scrollbar_set_thickness(node: &mut Node, thickness: f32) {
    node.widget::<Scrollbar>().0.thickness = thickness;
}

/// A part of the thickness.
#[no_mangle]
pub extern "C" fn es_scrollbar_set_corner(node: &mut Node, corner: f32) {
    node.widget::<Scrollbar>().0.corner = corner;
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_scrollbar_set_side(node: &mut Node, text: Text) {
    // SAFETY: guaranteed by the caller
    node.widget::<Scrollbar>().0.side = Side::read(unsafe { text.get() });
}

#[no_mangle]
pub extern "C" fn es_scrollbar_follow(
    node: &mut Node,
    list: &Area,
    screen: &Pair,
    is_vertical: bool,
) {
    let (bar, state) = node.widget::<Scrollbar>();
    bar.follow(state, *list, *screen, is_vertical);
}

/// What the list holds, and how much of it is seen.
#[no_mangle]
pub extern "C" fn es_scrollbar_set_range(node: &mut Node, start: f32, end: f32, page: f32) {
    let (bar, _) = node.widget::<Scrollbar>();
    bar.start = start;
    bar.range.end = end;
    bar.range.page = page;
}

#[no_mangle]
pub extern "C" fn es_scrollbar_set_position(node: &mut Node, position: f32) {
    let (bar, state) = node.widget::<Scrollbar>();
    bar.set_position(state, position);
}

/// Shows it for a while.
#[no_mangle]
pub extern "C" fn es_scrollbar_show(node: &mut Node) {
    let (bar, state) = node.widget::<Scrollbar>();
    bar.show(state);
}
