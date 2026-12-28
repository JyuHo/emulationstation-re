//! The frames of the windows and the buttons.

use crate::component_tree::Node;
use crate::texture_store::{give, Texture};
use es_utils::component::{Area, Pair};
use es_utils::frame_widget::Frame;
use std::sync::Arc;

fn frame(node: &mut Node) -> &mut Frame {
    node.widget::<Frame>().0
}

/// Makes a frame of a component.
#[no_mangle]
pub extern "C" fn es_frame_init(node: &mut Node, edge: u32, center: u32) {
    node.widget = Some(Box::new(Frame::new(edge, center)));
}

#[no_mangle]
pub extern "C" fn es_frame_set_edge(node: &mut Node, color: u32) {
    frame(node).edge = color;
}

#[no_mangle]
pub extern "C" fn es_frame_set_center(node: &mut Node, color: u32) {
    frame(node).center = color;
}

#[no_mangle]
pub extern "C" fn es_frame_set_corner(node: &mut Node, size: &Pair) {
    frame(node).corner = *size;
}

/// `is_default`: it is the picture of ES. False if it is not loaded yet.
#[no_mangle]
pub extern "C" fn es_frame_set_picture(
    node: &mut Node,
    texture: &Texture,
    is_default: bool,
) -> bool {
    let (frame, state) = node.widget::<Frame>();
    frame.set_picture(state, Arc::clone(&texture.0), is_default)
}

/// To call at each frame. True once its picture is loaded.
#[no_mangle]
pub extern "C" fn es_frame_arrive(node: &mut Node) -> bool {
    let (frame, state) = node.widget::<Frame>();
    frame.arrive(state)
}

/// False if its picture is empty.
#[no_mangle]
pub extern "C" fn es_frame_has_size(node: &mut Node) -> bool {
    frame(node).has_size()
}

/// `is_required`: its picture does not leave the memory.
#[no_mangle]
pub extern "C" fn es_frame_set_required(node: &mut Node, is_required: bool) {
    frame(node).held.set_required(is_required);
}

/// The result is closed with `es_texture_close`.
#[no_mangle]
pub extern "C" fn es_frame_texture(node: &mut Node) -> *mut Texture {
    give(frame(node).held.texture())
}

#[no_mangle]
pub extern "C" fn es_frame_animate(node: &mut Node, color: u32) {
    frame(node).other = color;
}

#[no_mangle]
pub extern "C" fn es_frame_set_time(node: &mut Node, time: f32) {
    frame(node).duration = time;
}

#[no_mangle]
pub extern "C" fn es_frame_is_animated(node: &mut Node) -> bool {
    frame(node).is_animated()
}

/// The edge, then the center.
#[no_mangle]
pub extern "C" fn es_frame_colors(node: &mut Node, out: &mut [u32; 2]) {
    let frame = frame(node);
    *out = [frame.edge, frame.center];
}

#[no_mangle]
pub extern "C" fn es_frame_corner(node: &mut Node, out: &mut Pair) {
    *out = frame(node).corner;
}

/// The place and the size of the frame around something.
#[no_mangle]
pub extern "C" fn es_frame_around(
    node: &mut Node,
    size: &Pair,
    position: &Pair,
    more: &Pair,
    out: &mut Area,
) {
    let origin = node.state.place.origin;
    *out = frame(node).around(*size, *position, *more, origin);
}
