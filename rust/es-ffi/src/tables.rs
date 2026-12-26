//! The tables of components and the rows of the menus.

use crate::component_tree::Node;
use crate::list::List;
use es_utils::component::{Area, Pair};
use es_utils::menu_row::{self, Item, Row};
use es_utils::table::{Cell, Length};
use es_utils::table_widget::{place_in_cell, Place, Side, Table, Update};

/// Makes a table of a component. `count`: its columns and its rows.
#[no_mangle]
pub extern "C" fn es_table_init(node: &mut Node, count: &Place) {
    node.widget = Some(Box::new(Table::new(*count)));
}

#[no_mangle]
pub extern "C" fn es_table_set_length(node: &mut Node, side: Side, index: i32, length: Length) {
    if let Ok(index) = usize::try_from(index) {
        node.widget::<Table>().0.set_length(side, index, length);
    }
}

/// In pixels, 0 out of the table.
#[no_mangle]
pub extern "C" fn es_table_length(node: &mut Node, side: Side, index: i32) -> f32 {
    let (table, state) = node.widget::<Table>();
    table.length(side, index, state.place.size)
}

/// Adds a cell after the others. True if it takes the focus.
#[no_mangle]
pub extern "C" fn es_table_add(node: &mut Node, cell: &Cell, sides: u32, update: Update) -> bool {
    node.widget::<Table>().0.add(*cell, sides, update)
}

#[no_mangle]
pub extern "C" fn es_table_remove(node: &mut Node, cell: usize) {
    node.widget::<Table>().0.remove(cell);
}

/// Gives the left, the top, the width and the height of a cell.
#[no_mangle]
pub extern "C" fn es_table_area(node: &mut Node, cell: usize, out: &mut Area) {
    let (table, state) = node.widget::<Table>();
    *out = table.area(cell, state.place.size);
}

/// The first column and the first row of a cell.
#[no_mangle]
pub extern "C" fn es_table_start(node: &mut Node, cell: usize, out: &mut Place) {
    if let Some(cell) = node.widget::<Table>().0.cell(cell) {
        *out = cell.start;
    }
}

/// The number of the cell at a place, or -1.
#[no_mangle]
pub extern "C" fn es_table_find(node: &mut Node, x: i32, y: i32) -> i32 {
    let cell = node.widget::<Table>().0.find([x, y]);
    cell.map_or(-1, |cell| cell as i32)
}

#[no_mangle]
pub extern "C" fn es_table_cursor(node: &mut Node, out: &mut Place) {
    *out = node.widget::<Table>().0.cursor();
}

#[no_mangle]
pub extern "C" fn es_table_set_cursor(node: &mut Node, place: &Place) {
    node.widget::<Table>().0.set_cursor(*place);
}

/// Whether the cursor is on something that can have the focus.
#[no_mangle]
pub extern "C" fn es_table_is_on_cell(node: &mut Node) -> bool {
    node.widget::<Table>().0.is_on_cell()
}

/// Gives the next place that can have the focus, or the first one of the table without `by`. False when there is none.
#[no_mangle]
pub extern "C" fn es_table_next(node: &mut Node, by: Option<&Place>, out: &mut Place) -> bool {
    let table = node.widget::<Table>().0;
    let place = by.map_or_else(|| table.first(), |by| table.next(*by));
    *out = place.unwrap_or(*out);
    place.is_some()
}

#[no_mangle]
pub extern "C" fn es_table_is_updated(node: &mut Node, cell: usize) -> bool {
    node.widget::<Table>().0.is_updated(cell)
}

/// Finds the lines around the cells again. `is_all`: around all of them.
#[no_mangle]
pub extern "C" fn es_table_update_lines(node: &mut Node, color: u32, is_all: bool) {
    let (table, state) = node.widget::<Table>();
    table.update_lines(state.place.size, color, is_all);
}

/// Where a component goes in its cell. `origin`: only for a picture.
#[no_mangle]
pub extern "C" fn es_table_place(cell: &Area, size: &Pair, origin: Option<&Pair>, out: &mut Pair) {
    *out = place_in_cell(*cell, *size, origin.copied());
}

/// The length of each stretched item of a row of a menu.
///
/// # Safety
/// The list of the items is valid.
#[no_mangle]
pub unsafe extern "C" fn es_menu_row_share(items: List<Item>, is_column: bool, total: f32) -> f32 {
    // SAFETY: guaranteed by the caller
    menu_row::share(unsafe { items.get() }, is_column.into(), total)
}

/// Gives the place of each item of a row of a menu.
///
/// # Safety
/// The list of the items is valid, and `out` has as many places.
#[no_mangle]
pub unsafe extern "C" fn es_menu_row_place(
    items: List<Item>,
    is_column: bool,
    start: f32,
    row: f32,
    thickness: f32,
    out: *mut [f32; 2],
) {
    // SAFETY: guaranteed by the caller
    let items = unsafe { items.get() };
    let places = menu_row::places(items, is_column.into(), start, row, thickness);
    for (i, place) in places.enumerate() {
        // SAFETY: there is a place for each item
        unsafe { out.add(i).write(place) };
    }
}

/// The first row that can be selected, or `current`.
///
/// # Safety
/// The list of the rows is valid.
#[no_mangle]
pub unsafe extern "C" fn es_menu_selectable(
    rows: List<Row>,
    cursor: i32,
    by: i32,
    current: i32,
) -> i32 {
    // SAFETY: guaranteed by the caller
    menu_row::selectable(unsafe { rows.get() }, cursor, by, current)
}
