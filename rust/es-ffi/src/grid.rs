//! The grids of pictures.

use crate::component_tree::Node;
use crate::text::{Text, Texts};
use es_utils::component::Pair;
use es_utils::grid_groups::Group;
use es_utils::grid_widget::{Dragged, GridView, Key, Move, Needed, Options, Released};
use std::ffi::c_void;

/// The grid of a component, and its size.
fn get(node: &mut Node) -> (&mut GridView, Pair) {
    let (grid, state) = node.widget::<GridView>();
    (grid, state.place.size)
}

/// Makes a grid of a component. Its options do not move as long as the component is there.
#[no_mangle]
pub extern "C" fn es_grid_init(node: &mut Node) -> *mut Options {
    node.widget = Some(Box::<GridView>::default());
    &mut get(node).0.options
}

/// To call before the other functions when they may have changed.
#[no_mangle]
pub extern "C" fn es_grid_set_items(node: &mut Node, count: i32, cursor: i32) {
    get(node).0.set_items(count, cursor);
}

/// Finds the size of the tiles. Gives the columns and the rows on the screen.
#[no_mangle]
pub extern "C" fn es_grid_measure(node: &mut Node, shown: &mut [i32; 2]) {
    let (grid, size) = get(node);
    *shown = grid.measure(size);
}

/// Back to the first tile.
#[no_mangle]
pub extern "C" fn es_grid_restart(node: &mut Node) {
    get(node).0.restart();
}

#[no_mangle]
pub extern "C" fn es_grid_camera(node: &mut Node) -> f32 {
    get(node).0.camera
}

/// How far it can scroll.
#[no_mangle]
pub extern "C" fn es_grid_length(node: &mut Node) -> f32 {
    get(node).0.length
}

#[no_mangle]
pub extern "C" fn es_grid_has_groups(node: &mut Node) -> bool {
    get(node).0.has_groups()
}

#[no_mangle]
pub extern "C" fn es_grid_ungroup(node: &mut Node, is_sorted: bool) {
    get(node).0.ungroup(is_sorted);
}

/// Places tiles that are sorted. Returns the number of groups.
///
/// # Safety
/// The list of the labels is valid.
#[no_mangle]
pub unsafe extern "C" fn es_grid_arrange(node: &mut Node, labels: Texts, is_sorted: bool) -> usize {
    let (grid, size) = get(node);
    // SAFETY: guaranteed by the caller
    let labels = unsafe { labels.get() };
    grid.arrange(&labels, is_sorted, size)
}

/// Gives a group. Its label is valid until they are arranged again.
#[no_mangle]
pub extern "C" fn es_grid_group(node: &mut Node, group: usize, label: &mut Text) -> Group {
    let (group, text) = get(node).0.group(group);
    *label = text.into();
    group
}

/// Gives the groups whose title is on the screen.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_grid_titles(
    node: &mut Node,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, group: usize),
) {
    let (grid, size) = get(node);
    for group in grid.titles(size) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, group) };
    }
}

/// Gives the tiles to look at, and what to do with each one.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_grid_prepare(
    node: &mut Node,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, tile: &Needed),
) {
    let (grid, size) = get(node);
    for tile in grid.prepare(size) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &tile) };
    }
}

/// Gives the middle of the tile of a place.
#[no_mangle]
pub extern "C" fn es_grid_place(node: &mut Node, place: i32, out: &mut Pair) {
    *out = get(node).0.place(place);
}

/// Where the band of a tile is, from the middle of the tile.
#[no_mangle]
pub extern "C" fn es_grid_band_scroll(node: &mut Node, middle: f32) -> f32 {
    get(node).0.band_scroll(middle)
}

/// Returns how much the list has to move.
#[no_mangle]
pub extern "C" fn es_grid_press_key(node: &mut Node, key: Key) -> i32 {
    get(node).0.press_key(key)
}

#[no_mangle]
pub extern "C" fn es_grid_release_keys(node: &mut Node) {
    get(node).0.release_keys();
}

/// The tile to select once the list has moved from `last`.
#[no_mangle]
pub extern "C" fn es_grid_step(node: &mut Node, last: i32) -> i32 {
    get(node).0.step(last)
}

/// Finds where the grid and the bands go to show the selected tile, that was `last`.
#[no_mangle]
pub extern "C" fn es_grid_select(node: &mut Node, last: i32) {
    let (grid, size) = get(node);
    grid.select(last, size);
}

#[no_mangle]
pub extern "C" fn es_grid_aim(node: &mut Node, is_animated: bool) -> Move {
    get(node).0.aim(is_animated)
}

#[no_mangle]
pub extern "C" fn es_grid_go(node: &mut Node, time: f32) {
    get(node).0.go(time);
}

#[no_mangle]
pub extern "C" fn es_grid_aim_band(node: &mut Node, is_animated: bool) -> Move {
    get(node).0.aim_band(is_animated)
}

#[no_mangle]
pub extern "C" fn es_grid_go_band(node: &mut Node, time: f32) {
    get(node).0.go_band(time);
}

/// To have the selected tile in the middle again.
#[no_mangle]
pub extern "C" fn es_grid_realign(node: &mut Node) {
    get(node).0.realign();
}

/// The tile to select when it changes, or -1.
#[no_mangle]
pub extern "C" fn es_grid_wheel(node: &mut Node, lines: i32) -> i32 {
    get(node).0.wheel(lines).unwrap_or(-1)
}

/// The tile in the middle when it is not the selected one, or -1.
#[no_mangle]
pub extern "C" fn es_grid_middle(node: &mut Node) -> i32 {
    get(node).0.middle().unwrap_or(-1)
}

/// `item`: the tile that a click would start, or -1. `is_held`: the mouse is on a tile.
#[no_mangle]
pub extern "C" fn es_grid_press(node: &mut Node, x: i32, y: i32, item: i32, is_held: bool) {
    let item = (item >= 0).then_some(item);
    get(node).0.press([x, y], item, is_held);
}

/// True for a long click.
#[no_mangle]
pub extern "C" fn es_grid_hold(node: &mut Node, elapsed: i32) -> bool {
    get(node).0.hold(elapsed)
}

/// The mouse moves with its button pressed.
#[no_mangle]
pub extern "C" fn es_grid_drag(node: &mut Node, x: i32, y: i32) -> Dragged {
    get(node).0.drag([x, y])
}

#[no_mangle]
pub extern "C" fn es_grid_release(node: &mut Node) -> Released {
    get(node).0.release()
}
