//! Where things are on the screen.

use crate::text::Text;
use es_utils::geometry::{self, Rect, Screen, Transform, Vector};
use std::ffi::c_void;

/// `other`, then `transform`.
#[no_mangle]
pub extern "C" fn es_transform_after(
    transform: &Transform,
    other: &Transform,
    out: &mut Transform,
) {
    *out = transform.after(other);
}

#[no_mangle]
pub extern "C" fn es_transform_apply(transform: &Transform, point: &Vector, out: &mut Vector) {
    *out = transform.apply(*point);
}

#[no_mangle]
pub extern "C" fn es_transform_translate(transform: &mut Transform, by: &Vector) {
    transform.translate(*by);
}

#[no_mangle]
pub extern "C" fn es_transform_scale(transform: &mut Transform, by: &Vector) {
    transform.scale(*by);
}

#[no_mangle]
pub extern "C" fn es_transform_rotate(transform: &mut Transform, angle: f32, axis: &Vector) {
    transform.rotate(angle, *axis);
}

#[no_mangle]
pub extern "C" fn es_transform_rotate_z(transform: &mut Transform, angle: f32) {
    transform.rotate_z(angle);
}

/// `limits`: left, right, bottom, top, near, far.
#[no_mangle]
pub extern "C" fn es_transform_project(transform: &mut Transform, limits: &[f32; 6]) {
    let [left, right, bottom, top, near, far] = *limits;
    transform.project((left, right), (bottom, top), (near, far));
}

#[no_mangle]
pub extern "C" fn es_transform_inverse(transform: &Transform, out: &mut Transform) {
    *out = transform.inverse();
}

#[no_mangle]
pub extern "C" fn es_transform_round(transform: &mut Transform) {
    transform.round();
}

#[no_mangle]
pub extern "C" fn es_rect_of_component(transform: &Transform, width: f32, height: f32) -> Rect {
    Rect::of_component(transform, width, height)
}

#[no_mangle]
pub extern "C" fn es_rect_overlaps(rect: &Rect, other: &Rect) -> bool {
    rect.overlaps(other)
}

#[no_mangle]
pub extern "C" fn es_screen_clip(screen: &Screen, rect: Rect, parent: Option<&Rect>) -> Rect {
    screen.clip(rect, parent.copied())
}

#[no_mangle]
pub extern "C" fn es_screen_in_margins(screen: &Screen, rect: Rect) -> Rect {
    if screen.has_margins() {
        screen.in_margins(rect)
    } else {
        rect
    }
}

/// `place`: x, y, width, height.
#[no_mangle]
pub extern "C" fn es_screen_shows(screen: &Screen, place: &[f32; 4], clip: Option<&Rect>) -> bool {
    screen.shows(*place, clip.copied())
}

#[no_mangle]
pub extern "C" fn es_screen_from_window(screen: &Screen, x: &mut i32, y: &mut i32) {
    (*x, *y) = screen.from_window(*x, *y);
}

#[no_mangle]
pub extern "C" fn es_screen_shape(width: i32, height: i32) -> Text {
    geometry::shape(width, height).as_bytes().into()
}

/// `chosen`: 0 if the user did not choose.
#[no_mangle]
pub extern "C" fn es_screen_font_scale(chosen: f32, width: i32, height: i32) -> f32 {
    geometry::font_scale(Some(chosen), width, height)
}

/// Gives the points of a rectangle with round corners. `place`: x, y, width, height.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_round_rect(
    place: &[f32; 4],
    radius: f32,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, x: f32, y: f32),
) {
    geometry::round_rect(*place, radius, |x, y| {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, x, y) }
    });
}
