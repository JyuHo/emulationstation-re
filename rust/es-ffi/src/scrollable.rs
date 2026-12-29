//! What scrolls by itself in a box.

use crate::list::List;
use es_utils::component::Pair;
use es_utils::scrollable::{self, Child, Scrollable};

#[no_mangle]
pub extern "C" fn es_scrollable_new() -> *mut Scrollable {
    Box::into_raw(Box::new(Scrollable::new()))
}

/// # Safety
/// `scrollable` comes from `es_scrollable_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_scrollable_free(scrollable: *mut Scrollable) {
    if !scrollable.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(scrollable) });
    }
}

#[no_mangle]
pub extern "C" fn es_scrollable_set_auto_scroll(scrollable: &mut Scrollable, auto_scroll: bool) {
    scrollable.set_auto_scroll(auto_scroll);
}

#[no_mangle]
pub extern "C" fn es_scrollable_reset(scrollable: &mut Scrollable) {
    scrollable.reset();
}

/// Advances the scroll by `delta_time` milliseconds, inside a box of `size`, with the children given.
///
/// # Safety
/// `size` is valid, and `children` has its items for the time of the call.
#[no_mangle]
pub unsafe extern "C" fn es_scrollable_update(
    scrollable: &mut Scrollable,
    delta_time: i32,
    size: &Pair,
    children: List<Child>,
) {
    // SAFETY: guaranteed by the caller
    let children = unsafe { children.get() };
    scrollable.update(delta_time, *size, children);
}

/// The furthest corner of the children, when they are at these places and have these sizes.
///
/// # Safety
/// `out` can be written, and `children` has its items for the time of the call.
#[no_mangle]
pub unsafe extern "C" fn es_scrollable_content_size(children: List<Child>, out: &mut Pair) {
    // SAFETY: guaranteed by the caller
    let children = unsafe { children.get() };
    *out = scrollable::content_size(children);
}

/// # Safety
/// `out` can be written.
#[no_mangle]
pub unsafe extern "C" fn es_scrollable_position(scrollable: &Scrollable, out: &mut Pair) {
    *out = scrollable.position;
}

#[no_mangle]
pub extern "C" fn es_scrollable_at_end(scrollable: &Scrollable) -> bool {
    scrollable.at_end
}
