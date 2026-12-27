//! A tile of a grid of games.

use crate::component_tree::Node;
use es_utils::component::{Area, Pair};
use es_utils::grid_tile::TilePlaces;
use es_utils::tile_widget::{Current, Fit, Options, TileView, Video};

fn get(node: &mut Node) -> &mut TileView {
    node.widget::<TileView>().0
}

/// Makes a tile of a component. Its options do not move as long as the component is there.
#[no_mangle]
pub extern "C" fn es_tile_init(node: &mut Node) -> *mut Options {
    node.widget = Some(Box::<TileView>::default());
    &mut get(node).options
}

/// The looks before those of the theme. `size`: of a tile that is not selected.
#[no_mangle]
pub extern "C" fn es_tile_reset(node: &mut Node, size: &Pair) {
    get(node).reset(*size);
}

/// To call before the other functions when the video may have changed.
#[no_mangle]
pub extern "C" fn es_tile_watch(node: &mut Node, video: &Video) {
    get(node).watch(*video);
}

#[no_mangle]
pub extern "C" fn es_tile_is_selected(node: &mut Node) -> bool {
    get(node).is_selected
}

/// `start`: where the background comes from, or null when it does not move.
#[no_mangle]
pub extern "C" fn es_tile_select(node: &mut Node, is_selected: bool, start: Option<&Pair>) {
    get(node).select(is_selected, start.copied());
}

/// How much it is selected, from 0 to 1. Returns whether it changes.
#[no_mangle]
pub extern "C" fn es_tile_set_zoom(node: &mut Node, zoom: f32) -> bool {
    get(node).set_zoom(zoom)
}

/// At a time from 0 to 1 of the selection, or of its end. Returns whether it changes.
#[no_mangle]
pub extern "C" fn es_tile_go(node: &mut Node, time: f32) -> bool {
    get(node).go(time)
}

/// How the picture takes its size, whatever the animations.
#[no_mangle]
pub extern "C" fn es_tile_fit(node: &mut Node) -> Fit {
    get(node).fit()
}

/// Finds the look at this time. It stays valid until the next one.
#[no_mangle]
pub extern "C" fn es_tile_update(node: &mut Node) -> *const Current {
    get(node).update()
}

/// When the picture has found its own size. `area`: its left, its top and its size.
#[no_mangle]
pub extern "C" fn es_tile_set_picture(node: &mut Node, area: &Area) {
    get(node).set_picture(*area);
}

/// The places of the last look, with the size that the picture has found.
#[no_mangle]
pub extern "C" fn es_tile_places(node: &mut Node) -> *const TilePlaces {
    &get(node).current.places
}

/// Gives the place then the size of the label. `picture`: the middle of the picture, then its size. Returns false when
/// there is no label.
#[no_mangle]
pub extern "C" fn es_tile_label(node: &mut Node, picture: &Area, out: &mut Area) -> bool {
    let (tile, state) = node.widget::<TileView>();
    let area = tile.label(state.place.size, *picture);
    *out = area.unwrap_or_default();
    area.is_some()
}

/// Gives the middle then the size of the video.
#[no_mangle]
pub extern "C" fn es_tile_video(node: &mut Node, out: &mut Area) {
    *out = get(node).video();
}

/// Gives the place then the size of the background, and returns its opacity. `has_picture`: the picture is not empty.
#[no_mangle]
pub extern "C" fn es_tile_background(node: &mut Node, has_picture: bool, out: &mut Area) -> u8 {
    let (tile, state) = node.widget::<TileView>();
    let [x, y, _] = state.place.position;
    *out = tile.background([x, y], has_picture);
    tile.background_opacity()
}

/// Whether the part of the screen where the picture is ends now. `has_label`: the label is drawn.
#[no_mangle]
pub extern "C" fn es_tile_end_picture(node: &mut Node, has_label: bool) -> bool {
    get(node).end_picture(has_label)
}
