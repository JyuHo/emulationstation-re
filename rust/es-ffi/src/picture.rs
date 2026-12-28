//! The pictures of the themes and the menus.

use crate::component_tree::Node;
use crate::pictures::LimitData;
use crate::texture_store::{give, shown, Texture};
use es_utils::component::Pair;
use es_utils::picture::{Options, Picture};

/// Makes a picture of a component. Its options do not move as long as the component is there.
#[no_mangle]
pub extern "C" fn es_picture_init(node: &mut Node, is_loaded_first: bool) -> *mut Options {
    node.widget = Some(Box::new(Picture::new(is_loaded_first)));
    &mut node.widget::<Picture>().0.options
}

/// Before another picture is asked: the ones that are not read yet are not needed any more.
#[no_mangle]
pub extern "C" fn es_picture_leave(node: &mut Node) {
    node.widget::<Picture>().0.held.leave();
}

/// After `es_picture_leave`. `waits`: the old picture stays there until this one is loaded. True if that is already done.
#[no_mangle]
pub extern "C" fn es_picture_show(node: &mut Node, texture: Option<&Texture>, waits: bool) -> bool {
    let (picture, state) = node.widget::<Picture>();
    picture.held.show(state, shown(texture), waits)
}

/// Shows it now.
#[no_mangle]
pub extern "C" fn es_picture_replace(node: &mut Node, texture: Option<&Texture>) {
    let (picture, state) = node.widget::<Picture>();
    picture.held.replace(state, shown(texture));
}

/// To call at each frame. True once the picture is loaded: call what finds its size, its corners and its colors.
#[no_mangle]
pub extern "C" fn es_picture_arrive(node: &mut Node) -> bool {
    let (picture, state) = node.widget::<Picture>();
    picture.held.arrive(state)
}

/// Whether another picture replaces this one once it is loaded.
#[no_mangle]
pub extern "C" fn es_picture_is_waiting(node: &mut Node) -> bool {
    node.widget::<Picture>().0.held.is_waiting()
}

#[no_mangle]
pub extern "C" fn es_picture_appear(node: &mut Node) {
    node.widget::<Picture>().0.held.appear();
}

/// `was_showing`: it was on the screen.
#[no_mangle]
pub extern "C" fn es_picture_disappear(node: &mut Node, was_showing: bool) {
    node.widget::<Picture>().0.held.disappear(was_showing);
}

/// Null if it has none. The result is closed with `es_texture_close`.
#[no_mangle]
pub extern "C" fn es_picture_texture(node: &mut Node) -> *mut Texture {
    give(node.widget::<Picture>().0.held.texture())
}

#[no_mangle]
pub extern "C" fn es_picture_has_texture(node: &mut Node) -> bool {
    node.widget::<Picture>().0.held.texture().is_some()
}

/// Finds its size for its texture. False if it does not know it yet.
#[no_mangle]
pub extern "C" fn es_picture_resize(node: &mut Node) -> bool {
    let (picture, state) = node.widget::<Picture>();
    picture.resize(state)
}

/// False if its texture is not loaded yet.
#[no_mangle]
pub extern "C" fn es_picture_update_corners(node: &mut Node) -> bool {
    let (picture, state) = node.widget::<Picture>();
    picture.update_corners(state)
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
