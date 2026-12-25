//! The tables of components and the rows of the menus.

use crate::list::List;
use es_utils::menu_row::{self, Item, Row};
use es_utils::table::{self, Cell, Length};

/// The length of a column or a row, 0 when it is out of the table.
///
/// # Safety
/// The list of the lengths is valid.
#[no_mangle]
pub unsafe extern "C" fn es_table_length(lengths: List<Length>, total: f32, index: i32) -> f32 {
    // SAFETY: guaranteed by the caller
    table::length(unsafe { lengths.get() }, total, index)
}

/// Gives the left, the top, the width and the height of a cell.
///
/// # Safety
/// The lists of the columns and the rows are valid.
#[no_mangle]
pub unsafe extern "C" fn es_table_area(
    cell: &Cell,
    columns: List<Length>,
    rows: List<Length>,
    size: &[f32; 2],
    out: &mut [f32; 4],
) {
    // SAFETY: guaranteed by the caller
    let (columns, rows) = unsafe { (columns.get(), rows.get()) };
    *out = cell.area(columns, rows, *size);
}

/// The number of the cell at a place, or -1.
///
/// # Safety
/// The list of the cells is valid.
#[no_mangle]
pub unsafe extern "C" fn es_table_find(cells: List<Cell>, x: i32, y: i32) -> i32 {
    // SAFETY: guaranteed by the caller
    table::find(unsafe { cells.get() }, [x, y]).map_or(-1, |cell| cell as i32)
}

/// Goes to the next cell that can have the focus. Returns false when there is none.
///
/// # Safety
/// The list of the cells is valid.
#[no_mangle]
pub unsafe extern "C" fn es_table_go(
    cells: List<Cell>,
    table: &[i32; 2],
    by: &[i32; 2],
    cursor: &mut [i32; 2],
) -> bool {
    // SAFETY: guaranteed by the caller
    let place = table::go(unsafe { cells.get() }, *table, *cursor, *by);
    *cursor = place.unwrap_or(*cursor);
    place.is_some()
}

/// Gives the start and the end of the lines around a cell, and returns their number.
#[no_mangle]
pub extern "C" fn es_table_borders(area: &[f32; 4], sides: u32, out: &mut [[f32; 4]; 4]) -> i32 {
    let mut count = 0;
    for (line, out) in table::borders(*area, sides).zip(out) {
        *out = line;
        count += 1;
    }
    count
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
