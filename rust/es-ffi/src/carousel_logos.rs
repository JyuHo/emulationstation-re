//! The carousels.

use crate::component_tree::Node;
use es_utils::carousel_logos::Logo;
use es_utils::carousel_widget::{CarouselView, Options};
use std::ffi::c_void;

/// Makes a carousel of a component. Its options do not move as long as the component is there.
#[no_mangle]
pub extern "C" fn es_carousel_init(node: &mut Node) -> *mut Options {
    node.widget = Some(Box::<CarouselView>::default());
    &mut node.widget::<CarouselView>().0.options
}

/// To call before the other functions when they may have changed. `velocity`: how fast it goes, and in which direction.
#[no_mangle]
pub extern "C" fn es_carousel_set_items(node: &mut Node, count: i32, cursor: i32, velocity: i32) {
    let carousel = node.widget::<CarouselView>().0;
    carousel.set_items(count, cursor, velocity);
}

#[no_mangle]
pub extern "C" fn es_carousel_camera(node: &mut Node) -> f32 {
    node.widget::<CarouselView>().0.camera
}

#[no_mangle]
pub extern "C" fn es_carousel_set_camera(node: &mut Node, camera: f32) {
    node.widget::<CarouselView>().0.camera = camera;
}

/// Gives the first item that is seen, and how many follow it.
#[no_mangle]
pub extern "C" fn es_carousel_seen(node: &mut Node, out: &mut [i32; 2]) {
    *out = node.widget::<CarouselView>().0.seen();
}

/// Gives the items whose logos will soon be seen.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_carousel_prepared(
    node: &mut Node,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, item: i32),
) {
    for item in node.widget::<CarouselView>().0.prepared() {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, item) };
    }
}

/// Gives the logos in the order to draw them.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_carousel_logos(
    node: &mut Node,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, logo: &Logo),
) {
    let (carousel, state) = node.widget::<CarouselView>();
    for logo in carousel.logos(state.place.size) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &logo) };
    }
}

/// Gets ready to go to the selected item.
#[no_mangle]
pub extern "C" fn es_carousel_aim(node: &mut Node) {
    node.widget::<CarouselView>().0.aim();
}

/// `time`: from 0 to 1. Goes there at once when it does not slide.
#[no_mangle]
pub extern "C" fn es_carousel_go(node: &mut Node, time: f32, slides: bool) {
    node.widget::<CarouselView>().0.go(time, slides);
}

#[no_mangle]
pub extern "C" fn es_carousel_press(node: &mut Node, x: i32, y: i32) {
    node.widget::<CarouselView>().0.press([x, y]);
}

/// True if this is a click.
#[no_mangle]
pub extern "C" fn es_carousel_release(node: &mut Node) -> bool {
    node.widget::<CarouselView>().0.release()
}

/// The mouse moves with its button pressed. Gives the item to select when it changes, or -1.
#[no_mangle]
pub extern "C" fn es_carousel_drag(node: &mut Node, x: i32, y: i32) -> i32 {
    let (carousel, state) = node.widget::<CarouselView>();
    carousel.drag([x, y], state.place.size).unwrap_or(-1)
}

/// Whether it is not on its selected item, once the mouse has moved it.
#[no_mangle]
pub extern "C" fn es_carousel_is_away(node: &mut Node) -> bool {
    node.widget::<CarouselView>().0.is_away()
}
