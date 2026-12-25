//! The groups of a grid of pictures, and the order of its tiles.

use crate::list::List;
use crate::text::{Text, Texts};
use es_utils::grid::Grid;
use es_utils::grid_groups::{Group, Groups, Style};
use es_utils::grid_order::{sorted, Rules, Tile};

#[repr(C)]
pub struct TileData {
    group: Text,
    value: Text,
    /// Its place when it was added.
    added: i32,
}

#[repr(C)]
pub struct RulesData {
    has_groups: bool,
    by_label: bool,
    first: Texts,
    last: Texts,
    has_values: bool,
    is_descending: bool,
}

/// Sorts the tiles. Returns false if they already are.
///
/// # Safety
/// The texts and the lists are valid, and `out` has as many places as there are tiles.
#[no_mangle]
pub unsafe extern "C" fn es_grid_sort(
    tiles: List<TileData>,
    rules: &RulesData,
    out: *mut i32,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (tiles, first, last) = unsafe { (tiles.get(), rules.first.get(), rules.last.get()) };
    let tiles: Vec<Tile> = tiles
        .iter()
        .map(|tile| {
            // SAFETY: guaranteed by the caller
            let (group, value) = unsafe { (tile.group.get(), tile.value.get()) };
            Tile {
                group,
                value,
                added: tile.added,
            }
        })
        .collect();
    let rules = Rules {
        has_groups: rules.has_groups,
        by_label: rules.by_label,
        first: &first,
        last: &last,
        has_values: rules.has_values,
        is_descending: rules.is_descending,
    };
    let Some(order) = sorted(&tiles, &rules) else {
        return false;
    };
    for (i, tile) in order.into_iter().enumerate() {
        // SAFETY: there is a place for each tile
        unsafe { out.add(i).write(tile as i32) };
    }
    true
}

#[no_mangle]
pub extern "C" fn es_groups_new() -> *mut Groups {
    Box::into_raw(Box::default())
}

/// # Safety
/// `groups` comes from `es_groups_new` and is not used after.
#[no_mangle]
pub unsafe extern "C" fn es_groups_close(groups: *mut Groups) {
    // SAFETY: guaranteed by the caller
    drop(unsafe { Box::from_raw(groups) });
}

#[no_mangle]
pub extern "C" fn es_groups_clear(groups: &mut Groups) {
    groups.clear();
}

/// Places tiles that are sorted. Returns the number of groups.
///
/// # Safety
/// The list of the labels is valid.
#[no_mangle]
pub unsafe extern "C" fn es_groups_arrange(
    groups: &mut Groups,
    labels: Texts,
    grid: &Grid,
    style: &Style,
) -> usize {
    // SAFETY: guaranteed by the caller
    groups.arrange(&unsafe { labels.get() }, *grid, *style);
    groups.groups().len()
}

/// Gives a group. Its label is valid until they are arranged again.
#[no_mangle]
pub extern "C" fn es_groups_get(groups: &Groups, group: usize, label: &mut Text) -> Group {
    *label = groups.label(group).into();
    groups.groups()[group]
}

/// Gives the left and the top of a tile. Returns false when it is in no group.
#[no_mangle]
pub extern "C" fn es_groups_place(groups: &Groups, tile: i32, out: &mut [f32; 2]) -> bool {
    let place = groups.place(tile);
    *out = place.unwrap_or(*out);
    place.is_some()
}

#[no_mangle]
pub extern "C" fn es_groups_length(groups: &Groups) -> f32 {
    groups.length()
}

#[no_mangle]
pub extern "C" fn es_groups_set_camera(groups: &mut Groups, camera: f32) {
    groups.set_camera(camera);
}

/// Where the grid goes to show the selected tile.
#[no_mangle]
pub extern "C" fn es_groups_follow(groups: &mut Groups, cursor: i32, seen: f32) -> f32 {
    groups.follow(cursor, seen)
}

/// Gives the first tile to prepare, and the last one.
#[no_mangle]
pub extern "C" fn es_groups_range(groups: &Groups, camera: f32, seen: f32, out: &mut [i32; 2]) {
    *out = groups.range(camera, seen);
}

/// The tile some rows further, or some bands further.
#[no_mangle]
pub extern "C" fn es_groups_by_rows(groups: &mut Groups, cursor: i32, rows: i32) -> i32 {
    groups.by_rows(cursor, rows)
}

/// The tile some columns further, in the same band.
#[no_mangle]
pub extern "C" fn es_groups_in_band(groups: &Groups, cursor: i32, by: i32) -> i32 {
    groups.in_band(cursor, by)
}

/// Gives the band that has to move to show this tile, and where. Returns false when there is none.
#[no_mangle]
pub extern "C" fn es_groups_show(
    groups: &mut Groups,
    cursor: i32,
    band: &mut i32,
    to: &mut f32,
) -> bool {
    let shown = groups.show(cursor);
    if let Some(shown) = shown {
        (*band, *to) = shown;
    }
    shown.is_some()
}

#[no_mangle]
pub extern "C" fn es_groups_stop_others(groups: &mut Groups, band: i32) {
    groups.stop_others(band);
}

#[no_mangle]
pub extern "C" fn es_groups_scroll_to(groups: &mut Groups, band: i32, scroll: f32) {
    groups.scroll_to(band, scroll);
}

#[no_mangle]
pub extern "C" fn es_groups_band_at(groups: &Groups, top: f32) -> i32 {
    groups.band_at(top)
}

#[no_mangle]
pub extern "C" fn es_groups_drag(groups: &mut Groups, band: i32, by: i32) {
    groups.drag(band, by);
}

/// Once the mouse has let a band go: gives where it goes, and the tile that is selected. Returns false when there is no
/// such band.
#[no_mangle]
pub extern "C" fn es_groups_drop(
    groups: &mut Groups,
    band: i32,
    to: &mut f32,
    cursor: &mut i32,
) -> bool {
    let place = groups.drop(band, *cursor);
    if let Some(place) = place {
        (*to, *cursor) = place;
    }
    place.is_some()
}

#[no_mangle]
pub extern "C" fn es_groups_is_near(groups: &Groups, tile: i32, seen: f32) -> bool {
    groups.is_near(tile, seen)
}

/// Where the band of a tile is, from the top of the tile.
#[no_mangle]
pub extern "C" fn es_groups_scroll_at(groups: &Groups, top: f32) -> f32 {
    groups.scroll_at(top)
}
