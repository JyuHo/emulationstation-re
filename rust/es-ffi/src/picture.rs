//! The pictures of the themes and the menus.

use crate::component_tree::Node;
use crate::pictures::LimitData;
use es_utils::component::Pair;
use es_utils::picture::{Options, Picture};

/// Makes a picture of a component. Its options do not move as long as the component is there.
#[no_mangle]
pub extern "C" fn es_picture_init(node: &mut Node, is_loaded_first: bool) -> *mut Options {
    node.widget = Some(Box::new(Picture::new(is_loaded_first)));
    &mut node.widget::<Picture>().0.options
}

/// Finds its size for a texture of this size.
#[no_mangle]
pub extern "C" fn es_picture_resize(node: &mut Node, texture: &Pair, is_tiled: bool) {
    let (picture, state) = node.widget::<Picture>();
    picture.resize(state, *texture, is_tiled);
}

#[no_mangle]
pub extern "C" fn es_picture_update_corners(
    node: &mut Node,
    texture: &Pair,
    is_tiled: bool,
    is_drawing: bool,
) {
    let (picture, state) = node.widget::<Picture>();
    picture.update_corners(state, *texture, is_tiled, is_drawing);
}

/// After a change of its colors or of its opacity.
#[no_mangle]
pub extern "C" fn es_picture_update_colors(node: &mut Node) {
    let (picture, state) = node.widget::<Picture>();
    picture.update_colors(state);
}

/// After a change of its round corners. `is_in_shader`: its shader makes them.
#[no_mangle]
pub extern "C" fn es_picture_update_cut(node: &mut Node, is_in_shader: bool) {
    let (picture, state) = node.widget::<Picture>();
    picture.update_cut(state, is_in_shader);
}

/// The size for the other components.
#[no_mangle]
pub extern "C" fn es_picture_shown_size(node: &mut Node, out: &mut Pair) {
    let (picture, state) = node.widget::<Picture>();
    *out = picture.shown_size(state);
}

/// The size to load it at. False for its own size.
#[no_mangle]
pub extern "C" fn es_picture_loaded_size(
    node: &mut Node,
    screen: &Pair,
    limit: &mut LimitData,
) -> bool {
    let (picture, state) = node.widget::<Picture>();
    let size = picture.loaded_size(state, *screen);
    if let Some(size) = size {
        *limit = size.into();
    }
    size.is_some()
}
