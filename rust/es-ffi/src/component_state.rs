//! The state of a component. Rust owns it, and C++ reads and writes its fields until its classes are gone.
//! A [`State`] is the start of its [`Node`].

use crate::component::{ComponentChange, ComponentValue};
use crate::component_tree::Node;
use crate::text::Text;
use es_utils::component::{Area, Pair, Space};
use es_utils::component_state::State;
use std::ffi::c_void;

/// `owner`: the C++ object.
#[no_mangle]
pub extern "C" fn es_component_new(owner: *mut c_void) -> *mut Node {
    Box::into_raw(Box::new(Node::new(owner)))
}

/// # Safety
/// `node` comes from `es_component_new`, and nothing uses it any more. Null does nothing.
#[no_mangle]
pub unsafe extern "C" fn es_component_free(node: *mut Node) {
    if node.is_null() {
        return;
    }
    // SAFETY: guaranteed by the caller
    drop(unsafe { Box::from_raw(node) });
}

/// `turned`: the size that the origin of the rotation is a part of.
#[no_mangle]
pub extern "C" fn es_component_update_transform(state: &mut State, turned: &Pair) {
    state.update_transform(*turned);
}

#[no_mangle]
pub extern "C" fn es_component_seen_opacity(state: &State) -> u8 {
    state.seen_opacity()
}

#[no_mangle]
pub extern "C" fn es_component_place_in(state: &State, parent: &Area, out: &mut Area) {
    *out = state.in_parent(*parent);
}

#[no_mangle]
pub extern "C" fn es_component_room(state: &State, size: &Pair, out: &mut Area) {
    *out = state.inside(*size);
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_component_read(
    state: &State,
    name: Text,
    space: &Space,
) -> ComponentValue {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    state.property(name, space).into()
}

/// What the property changes. The caller does it: the components have their own ways to do so.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_component_write(
    state: &mut State,
    name: Text,
    value: &ComponentValue,
    space: &Space,
) -> ComponentChange {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    let value = value.get();
    value
        .and_then(|value| state.change(name, value, space))
        .into()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn null_is_ignored() {
        // SAFETY: null is accepted
        unsafe { es_component_free(std::ptr::null_mut()) };
    }
}
