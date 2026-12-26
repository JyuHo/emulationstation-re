//! A tile of a grid of games.

use es_utils::grid_tile::{self, Around, Tile, TilePlaces};

#[no_mangle]
pub extern "C" fn es_tile_places(tile: &Tile) -> TilePlaces {
    tile.places()
}

/// Writes the place then the size of the background.
#[no_mangle]
pub extern "C" fn es_tile_background(
    tile: &[f32; 2],
    places: &TilePlaces,
    top: f32,
    padding: &[f32; 2],
    around: Around,
    out: &mut [f32; 4],
) {
    *out = grid_tile::background(*tile, places, top, *padding, around);
}

/// Moves the background on the way from the tile that was selected.
#[no_mangle]
pub extern "C" fn es_tile_slide(
    start: &[f32; 2],
    tile: &[f32; 2],
    part: f32,
    background: &mut [f32; 2],
) {
    *background = grid_tile::slide(*start, *tile, *background, part);
}

/// `from` becomes the result.
///
/// # Safety
/// Both have `count` numbers, and are not the same.
#[no_mangle]
pub unsafe extern "C" fn es_tile_mix(from: *mut f32, to: *const f32, count: usize, part: f32) {
    // SAFETY: guaranteed by the caller
    let (from, to) = unsafe {
        (
            std::slice::from_raw_parts_mut(from, count),
            std::slice::from_raw_parts(to, count),
        )
    };
    grid_tile::mix(from, to, part);
}
