//! The order of the tiles of a grid.

use crate::list::List;
use crate::text::{Text, Texts};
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
