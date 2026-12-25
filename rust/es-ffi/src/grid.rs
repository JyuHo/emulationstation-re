//! The grids of pictures.

use es_utils::grid::{self, Center, Grid, Request, Selection};

#[no_mangle]
pub extern "C" fn es_grid_new(request: &Request) -> Grid {
    request.grid()
}

/// The first tile of the first line on the screen, once the selection has moved.
#[no_mangle]
pub extern "C" fn es_grid_start(
    grid: &Grid,
    cursor: i32,
    last: i32,
    start: i32,
    count: i32,
    center: Center,
    is_loop: bool,
) -> i32 {
    let selection = Selection {
        cursor,
        last,
        start,
        count,
    };
    grid.start(selection, center, is_loop)
}

#[no_mangle]
pub extern "C" fn es_grid_camera(grid: &Grid, start: i32) -> f32 {
    grid.camera(start)
}

/// The first tile to prepare, and the last one.
#[no_mangle]
pub extern "C" fn es_grid_range(grid: &Grid, camera: f32, out: &mut [i32; 2]) {
    *out = grid.range(camera);
}

#[no_mangle]
pub extern "C" fn es_grid_length(grid: &Grid, count: i32) -> f32 {
    grid.length(count)
}

#[no_mangle]
pub extern "C" fn es_grid_turn(grid: &Grid, count: i32) -> f32 {
    grid.turn(count)
}

#[no_mangle]
pub extern "C" fn es_grid_middle(grid: &Grid, camera: f32) -> i32 {
    grid.middle(camera)
}

#[no_mangle]
pub extern "C" fn es_grid_drag(
    grid: &Grid,
    camera: f32,
    by: i32,
    length: f32,
    center: Center,
    is_loop: bool,
) -> f32 {
    grid.dragged(camera, by, length, center, is_loop)
}

#[no_mangle]
pub extern "C" fn es_grid_wheel(
    grid: &Grid,
    cursor: i32,
    lines: i32,
    count: i32,
    is_loop: bool,
) -> i32 {
    grid.wheeled(cursor, lines, count, is_loop)
}

/// The place at a time of a scroll, that goes from 0 to 1.
#[no_mangle]
pub extern "C" fn es_grid_slide(from: f32, to: f32, time: f32) -> f32 {
    grid::slide(from, to, time)
}

#[no_mangle]
pub extern "C" fn es_grid_inside(tile: i32, count: i32, is_loop: bool) -> i32 {
    grid::inside(tile, count, is_loop)
}

#[no_mangle]
pub extern "C" fn es_grid_cell(grid: &Grid, tile: i32, count: i32, out: &mut [i32; 2]) {
    *out = grid.cell(tile, count);
}

/// The tile of a place that can be out of the grid, -1 for none.
#[no_mangle]
pub extern "C" fn es_grid_looped(grid: &Grid, place: i32, count: i32) -> i32 {
    grid.looped(place, count).unwrap_or(-1)
}
